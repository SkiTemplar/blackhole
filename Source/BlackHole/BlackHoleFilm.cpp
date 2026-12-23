#include "BlackHoleFilm.h"

#include "Misc/Paths.h"

TOptional<FBlackHoleFilmTrack> FBlackHoleFilmTrack::Parse(const FString& Text)
{
	FBlackHoleFilmTrack Track;
	FString Range;
	if (!Text.Split(TEXT("="), &Track.Name, &Range) || Track.Name.IsEmpty())
	{
		return {};
	}
	FString From = Range;
	FString To = Range;
	Range.Split(TEXT(":"), &From, &To);
	if (!LexTryParseString(Track.From, *From) || !LexTryParseString(Track.To, *To))
	{
		return {};
	}
	Track.Name.ToLowerInline();
	return Track;
}

double FBlackHoleFilmTrack::Evaluate(double Alpha) const
{
	if (Name == TEXT("distance") && From > 0.0 && To > 0.0)
	{
		return From * FMath::Pow(To / From, Alpha);
	}
	return FMath::Lerp(From, To, Alpha);
}

double FBlackHoleFilm::AlphaAt(int32 Frame) const
{
	return NumFrames > 1 ? double(Frame) / double(NumFrames - 1) : 0.0;
}

FString FBlackHoleFilm::PathAt(int32 Frame) const
{
	return Folder / FString::Printf(TEXT("%05d.png"), Frame);
}
