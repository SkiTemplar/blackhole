#include "KerrGeodesic.h"

#include "KerrPhysics.h"

namespace
{
	/** Función f y vector nulo l de la métrica g = eta + f l l, con l_t = 1. */
	struct FKerrSchild
	{
		double F;
		FVector3d L;
	};

	FKerrSchild EvaluateMetric(const FVector3d& X, double A)
	{
		const double R = KerrGeodesic::Radius(X, A);
		const double R2 = R * R;
		const double InvRho2 = 1.0 / (R2 + A * A);
		return {
			2.0 * R2 * R / (R2 * R2 + A * A * X.Z * X.Z),
			FVector3d((R * X.X + A * X.Y) * InvRho2, (R * X.Y - A * X.X) * InvRho2, X.Z / R)
		};
	}

	struct FVector4Contra
	{
		double T;
		FVector3d S;
	};

	double Dot(const FVector4Contra& U, const FVector4Contra& V, const FKerrSchild& G)
	{
		const double LU = U.T + G.L.Dot(U.S);
		const double LV = V.T + G.L.Dot(V.S);
		return -U.T * V.T + U.S.Dot(V.S) + G.F * LU * LV;
	}

	FVector4Contra AddScaled(const FVector4Contra& U, const FVector4Contra& V, double Scale)
	{
		return { U.T + V.T * Scale, U.S + V.S * Scale };
	}

	FVector4d Lower(const FVector4Contra& V, const FKerrSchild& G)
	{
		const double FL = G.F * (V.T + G.L.Dot(V.S));
		return FVector4d(-V.T + FL, V.S.X + FL * G.L.X, V.S.Y + FL * G.L.Y, V.S.Z + FL * G.L.Z);
	}
}

namespace KerrGeodesic
{
	double Radius(const FVector3d& X, double A)
	{
		const double B = X.SquaredLength() - A * A;
		return FMath::Sqrt(0.5 * (B + FMath::Sqrt(B * B + 4.0 * A * A * X.Z * X.Z)));
	}

	FDerivative Derivative(const FState& State, double A)
	{
		const FVector3d& X = State.X;
		const FVector3d& Q = State.Q;
		const double R = Radius(X, A);
		const double R2 = R * R;
		const double R3 = R2 * R;
		const double A2 = A * A;
		const double Rho2 = R2 + A2;
		const double InvRho2 = 1.0 / Rho2;
		const double InvD = 1.0 / (R2 * R2 + A2 * X.Z * X.Z);

		const double F = 2.0 * R3 * InvD;
		const FVector3d L((R * X.X + A * X.Y) * InvRho2, (R * X.Y - A * X.X) * InvRho2, X.Z / R);
		const double LQ = L.Dot(Q);
		const double S = 1.0 + LQ;

		const FVector3d GradR(X.X * R3 * InvD, X.Y * R3 * InvD, X.Z * R * Rho2 * InvD);

		const double DFdR = 2.0 * R2 * (3.0 - 4.0 * R2 * R2 * InvD) * InvD;
		FVector3d GradF = GradR * DFdR;
		GradF.Z -= 4.0 * A2 * R3 * X.Z * InvD * InvD;

		const double DLQdR = (X.X * Q.X + X.Y * Q.Y - 2.0 * R * (L.X * Q.X + L.Y * Q.Y)) * InvRho2
			- X.Z * Q.Z / R2;
		const FVector3d GradLQ = GradR * DLQdR
			+ FVector3d((R * Q.X - A * Q.Y) * InvRho2, (R * Q.Y + A * Q.X) * InvRho2, Q.Z / R);

		return { Q - L * (F * S), GradF * (0.5 * S * S) + GradLQ * (F * S) };
	}

	FState Step(const FState& State, double A, double StepScale)
	{
		const auto Advance = [&State](const FDerivative& D, double H) -> FState
		{
			return { State.X + D.DX * H, State.Q + D.DQ * H };
		};

		const FDerivative K1 = Derivative(State, A);
		const double H = StepScale * Radius(State.X, A) / K1.DX.Length();
		const FDerivative K2 = Derivative(Advance(K1, 0.5 * H), A);
		const FDerivative K3 = Derivative(Advance(K2, 0.5 * H), A);
		const FDerivative K4 = Derivative(Advance(K3, H), A);
		return {
			State.X + (K1.DX + K2.DX * 2.0 + K3.DX * 2.0 + K4.DX) * (H / 6.0),
			State.Q + (K1.DQ + K2.DQ * 2.0 + K3.DQ * 2.0 + K4.DQ) * (H / 6.0)
		};
	}

	double Hamiltonian(const FState& State, double A)
	{
		const FKerrSchild G = EvaluateMetric(State.X, A);
		const double S = 1.0 + G.L.Dot(State.Q);
		return 0.5 * (-1.0 + State.Q.SquaredLength() - G.F * S * S);
	}

	double AngularMomentum(const FState& State)
	{
		return State.X.X * State.Q.Y - State.X.Y * State.Q.X;
	}

	double CarterConstant(const FState& State, double A)
	{
		const FVector3d& X = State.X;
		const double CosTheta = X.Z / Radius(X, A);
		const double SinTheta = FMath::Sqrt(FMath::Max(1e-300, 1.0 - CosTheta * CosTheta));
		// dX/dtheta con r y phi fijos.
		const FVector3d DTheta(X.X * CosTheta / SinTheta, X.Y * CosTheta / SinTheta, -Radius(X, A) * SinTheta);
		const double PTheta = DTheta.Dot(State.Q);
		const double Lz = AngularMomentum(State);
		return PTheta * PTheta + CosTheta * CosTheta * (Lz * Lz / (SinTheta * SinTheta) - A * A);
	}

	double DiskEmittedEnergy(const FState& State, double Spin)
	{
		const double R = Radius(State.X, Spin);
		// El fotón real recorre el rayo al revés: su momento angular es el opuesto al trazado.
		return Kerr::OrbitalTimeComponent(R, Spin)
			* (1.0 + Kerr::OrbitalFrequency(R, Spin) * AngularMomentum(State));
	}

	double DiskEmissionCosine(const FState& State, double Spin)
	{
		// En el ecuador, la componente normal del momento es p_theta / r = -Q_z.
		return FMath::Abs(State.Q.Z) / DiskEmittedEnergy(State, Spin);
	}

	double JetEmittedEnergy(const FState& State, double A)
	{
		// En el tiempo invertido del trazado, el gas que sale del agujero se mueve hacia él.
		const FKerrSchild G = EvaluateMetric(State.X, A);
		const double Vz = State.X.Z >= 0.0 ? -JetSpeed : JetSpeed;
		const double LV = 1.0 + G.L.Z * Vz;
		return (1.0 - State.Q.Z * Vz) / FMath::Sqrt(1.0 - JetSpeed * JetSpeed - G.F * LV * LV);
	}

	EOutcome Trace(FState& State, double A, double StepScale, double EscapeRadius, int32 MaxSteps)
	{
		const double Horizon = Kerr::HorizonRadius(A);
		for (int32 I = 0; I < MaxSteps; ++I)
		{
			const double PreviousR = Radius(State.X, A);
			State = Step(State, A, StepScale);
			const double R = Radius(State.X, A);
			if (R < Horizon)
			{
				return EOutcome::Captured;
			}
			if (R > EscapeRadius && R > PreviousR)
			{
				return EOutcome::Escaped;
			}
		}
		return EOutcome::StepLimit;
	}

	FTetrad MakeStaticTetrad(const FVector3d& Position, const FVector3d& Forward,
		const FVector3d& Right, const FVector3d& Up, double A)
	{
		const double R = Position.Length();
		const double CosTheta = FMath::Clamp(Position.Z / R, -1.0 + 1e-12, 1.0 - 1e-12);
		const double SinTheta = FMath::Sqrt(1.0 - CosTheta * CosTheta);
		const double Phi = FMath::Atan2(Position.Y, Position.X);
		const double C = FMath::Cos(Phi);
		const double S = FMath::Sin(Phi);
		const double Delta = R * R - 2.0 * R + A * A;

		// Base coordenada en Kerr-Schild: x + i y = (r + i A) sin(theta) e^{i phi}.
		const FVector3d DR(SinTheta * C, SinTheta * S, CosTheta);
		const FVector3d DTheta((R * C - A * S) * CosTheta, (R * S + A * C) * CosTheta, -R * SinTheta);
		const FVector3d DPhi(-(R * S + A * C) * SinTheta, (R * C - A * S) * SinTheta, 0.0);

		const FVector3d RHat = DR;
		const FVector3d ThetaHat(CosTheta * C, CosTheta * S, -SinTheta);
		const FVector3d PhiHat(-S, C, 0.0);

		FTetrad Result;
		Result.Position = FVector3d((R * C - A * S) * SinTheta, (R * S + A * C) * SinTheta, R * CosTheta);
		const FKerrSchild G = EvaluateMetric(Result.Position, A);
		check(G.F < 1.0);

		const auto ToKerrSchild = [&](const FVector3d& D) -> FVector4Contra
		{
			const double VR = D.Dot(RHat);
			// dphi_KS = dphi_BL + (A / Delta) dr.
			const double VPhi = D.Dot(PhiHat) / (R * SinTheta) + A / Delta * VR;
			return { 0.0, DR * VR + DTheta * (D.Dot(ThetaHat) / R) + DPhi * VPhi };
		};

		const FVector4Contra U{ 1.0 / FMath::Sqrt(1.0 - G.F), FVector3d::ZeroVector };
		FVector4Contra Axes[3] = { ToKerrSchild(Forward), ToKerrSchild(Right), ToKerrSchild(Up) };
		for (int32 I = 0; I < 3; ++I)
		{
			Axes[I] = AddScaled(Axes[I], U, Dot(Axes[I], U, G));
			for (int32 J = 0; J < I; ++J)
			{
				Axes[I] = AddScaled(Axes[I], Axes[J], -Dot(Axes[I], Axes[J], G));
			}
			const double InvLength = 1.0 / FMath::Sqrt(Dot(Axes[I], Axes[I], G));
			Axes[I] = { Axes[I].T * InvLength, Axes[I].S * InvLength };
		}

		Result.Time = Lower(U, G);
		Result.Forward = Lower(Axes[0], G);
		Result.Right = Lower(Axes[1], G);
		Result.Up = Lower(Axes[2], G);
		return Result;
	}

	FState MakeRay(const FTetrad& Tetrad, const FVector3d& N)
	{
		const FVector4d Raw = Tetrad.Time + Tetrad.Forward * N.X + Tetrad.Right * N.Y + Tetrad.Up * N.Z;
		const double InvEnergy = -1.0 / Raw.X;
		return { Tetrad.Position, FVector3d(Raw.Y, Raw.Z, Raw.W) * InvEnergy };
	}
}
