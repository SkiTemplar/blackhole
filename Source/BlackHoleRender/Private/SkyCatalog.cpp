#include "SkyCatalog.h"

#include "Async/ParallelFor.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogBlackHoleSky, Log, All);

namespace
{
	constexpr int32 FloatsPerStar = 5;
	constexpr double GalaxyTiltDegrees = 35.0; // Para que la Vía Láctea no quede paralela al disco.

	FString SkyFile(const TCHAR* Name)
	{
		return FPaths::ProjectContentDir() / TEXT("Sky") / Name;
	}

	/** Promedia bloques de 2x2 en luz lineal: en sRGB las estrellas débiles se apagarían al alejarse. */
	TArray64<FColor> HalveMip(const TArray64<FColor>& Source, FIntPoint Size)
	{
		const FIntPoint Half(FMath::Max(1, Size.X / 2), FMath::Max(1, Size.Y / 2));
		TArray64<FColor> Result;
		Result.SetNumUninitialized(int64(Half.X) * Half.Y);
		ParallelFor(Half.Y, [&](int32 Y)
		{
			const int32 Y0 = FMath::Min(2 * Y, Size.Y - 1);
			const int32 Y1 = FMath::Min(2 * Y + 1, Size.Y - 1);
			for (int32 X = 0; X < Half.X; ++X)
			{
				const int32 X0 = FMath::Min(2 * X, Size.X - 1);
				const int32 X1 = FMath::Min(2 * X + 1, Size.X - 1);
				const auto At = [&](int32 I, int32 J) { return FLinearColor(Source[int64(J) * Size.X + I]); };
				Result[int64(Y) * Half.X + X] = ((At(X0, Y0) + At(X1, Y0) + At(X0, Y1) + At(X1, Y1)) * 0.25f).ToFColorSRGB();
			}
		});
		return Result;
	}

	bool LoadMap(FSkyData& Data)
	{
		TArray64<uint8> File;
		FImage Image;
		if (!FFileHelper::LoadFileToArray(File, *SkyFile(TEXT("ViaLactea.jpg")))
			|| !FImageUtils::DecompressImage(File.GetData(), File.Num(), Image))
		{
			return false;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		FIntPoint Size(Image.SizeX, Image.SizeY);
		Data.MapSize = Size;
		Data.MapMips.Emplace(Image.AsBGRA8());
		while (Size.X > 1 || Size.Y > 1)
		{
			Data.MapMips.Add(HalveMip(Data.MapMips.Last(), Size));
			Size = FIntPoint(FMath::Max(1, Size.X / 2), FMath::Max(1, Size.Y / 2));
		}
		return true;
	}
}

namespace SkyCatalog
{
	int32 CellIndex(const FVector3f& D)
	{
		// Mismas cuentas que SkyCellIndex en BlackHoleSky.ush.
		const FVector3f Size = D.GetAbs();
		const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
		const float Major = Size[Axis];
		const float U = D[(Axis + 1) % 3] / Major;
		const float V = D[(Axis + 2) % 3] / Major;
		const auto ToCell = [](float T) { return FMath::Clamp(int32((0.5f * T + 0.5f) * FaceCells), 0, FaceCells - 1); };
		const int32 Face = 2 * Axis + (D[Axis] < 0.0f ? 1 : 0);
		return (Face * FaceCells + ToCell(V)) * FaceCells + ToCell(U);
	}

	FSkyGrid BuildGrid(TConstArrayView<FSkyStar> Stars)
	{
		constexpr int32 NumProbes = 8;
		TArray<TArray<int32>> Cells;
		Cells.SetNum(NumCells);
		for (int32 Index = 0; Index < Stars.Num(); ++Index)
		{
			const FVector3f Center = Stars[Index].Direction;
			FVector3f TangentX, TangentY;
			Center.FindBestAxisVectors(TangentX, TangentY);
			Cells[CellIndex(Center)].Add(Index);
			for (int32 I = 0; I < NumProbes; ++I)
			{
				const float Angle = UE_TWO_PI * I / NumProbes;
				const FVector3f Offset = TangentX * FMath::Cos(Angle) + TangentY * FMath::Sin(Angle);
				Cells[CellIndex(Center + Offset * StarRadius)].AddUnique(Index);
			}
		}

		FSkyGrid Grid;
		Grid.Offsets.Reserve(NumCells + 1);
		Grid.Stars.Reserve(Stars.Num() * 2);
		for (const TArray<int32>& Cell : Cells)
		{
			Grid.Offsets.Add(uint32(Grid.Stars.Num()));
			for (const int32 Index : Cell)
			{
				Grid.Stars.Add(Stars[Index]);
			}
		}
		Grid.Offsets.Add(uint32(Grid.Stars.Num()));
		return Grid;
	}

	FAxes MakeAxes(double YawDegrees)
	{
		const double Yaw = FMath::DegreesToRadians(YawDegrees);
		const double Tilt = FMath::DegreesToRadians(GalaxyTiltDegrees);
		// La cámara de partida está en +X: el centro galáctico queda detrás del agujero.
		const FVector3d Center(-FMath::Cos(Yaw), -FMath::Sin(Yaw), 0.0);
		const FVector3d Side(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0.0);
		const FVector3d Pole = Side * FMath::Sin(Tilt) + FVector3d(0.0, 0.0, FMath::Cos(Tilt));
		return { Center, FVector3d::CrossProduct(Pole, Center), Pole };
	}

	TArray<FSkyStar> LoadStars()
	{
		TArray<uint8> File;
		constexpr int32 StarBytes = FloatsPerStar * sizeof(float);
		if (!FFileHelper::LoadFileToArray(File, *SkyFile(TEXT("Estrellas.bin"))) || File.Num() % StarBytes != 0)
		{
			return {};
		}
		TArray<FSkyStar> Stars;
		Stars.Reserve(File.Num() / StarBytes);
		for (int32 Offset = 0; Offset < File.Num(); Offset += StarBytes)
		{
			float V[FloatsPerStar];
			FMemory::Memcpy(V, File.GetData() + Offset, StarBytes);
			Stars.Add({ FVector3f(V[0], V[1], V[2]), V[3], V[4] });
		}
		return Stars;
	}

	TSharedPtr<const FSkyData, ESPMode::ThreadSafe> Load()
	{
		const double Start = FPlatformTime::Seconds();
		const TSharedRef<FSkyData, ESPMode::ThreadSafe> Data = MakeShared<FSkyData, ESPMode::ThreadSafe>();
		const TArray<FSkyStar> Stars = LoadStars();
		if (Stars.IsEmpty() || !LoadMap(*Data))
		{
			UE_LOG(LogBlackHoleSky, Error, TEXT("No se pudo cargar el cielo real de Content/Sky; se usa el procedimental."));
			return nullptr;
		}
		Data->Grid = BuildGrid(Stars);
		UE_LOG(LogBlackHoleSky, Log, TEXT("Cielo real: %d estrellas y mapa de %d x %d en %.2f s."),
			Stars.Num(), Data->MapSize.X, Data->MapSize.Y, FPlatformTime::Seconds() - Start);
		return Data;
	}
}
