#pragma once

#include "Contracts/GlasslineTypes.h"

// First-person art in centimeters, in camera axes (+X toward the muzzle).
// Each profile has its own silhouette. The three existing animated assets take
// precedence when installed and also have profiles for stripped-down builds.
namespace GlasslineWeaponShapes
{
	enum class Family { Pistol, SMG, Rifle, Shotgun, Sniper, Support };
	enum class Finish { Body, Steel, Rubber, Lens };
	enum class Feature { Plain, Short, Shroud, Heavy, Long, Twin, Pump, Auto, TopFeed, Bullpup, Optic, Bolt };

	struct Profile
	{
		EGlasslineWeaponId Id;
		Family Kind;
		Feature Style;
		float Nose;
		float Tail;
		float Width;
		float Optic;
	};
	using Id = EGlasslineWeaponId;
	inline constexpr Profile Profiles[] = {
		{Id::S4_Talon, Family::Pistol, Feature::Plain, 17, 5, 3.5f, 0},
		{Id::P8_Wren, Family::Pistol, Feature::Short, 13, 4, 3.1f, 0},
		{Id::P14_Osprey, Family::Pistol, Feature::Shroud, 21, 5, 3.5f, 0},
		{Id::P45_Rook, Family::Pistol, Feature::Heavy, 23, 6, 4.6f, 0},
		{Id::P57_Kite, Family::Pistol, Feature::Long, 19, 4, 3.0f, 0},
		{Id::P2_Twin, Family::Pistol, Feature::Twin, 16, 4, 3.2f, 0},
		{Id::KP9_Viper, Family::SMG, Feature::Plain, 33, 19, 5, 0},
		{Id::K10_Whisper, Family::SMG, Feature::Shroud, 42, 12, 4, 0},
		{Id::K5_Metro, Family::SMG, Feature::Short, 28, 14, 4, 0},
		{Id::K45_Rivet, Family::SMG, Feature::Heavy, 34, 19, 6, 0},
		{Id::K90_Swarm, Family::SMG, Feature::TopFeed, 32, 22, 7, 0},
		{Id::S12_Bulwark, Family::Shotgun, Feature::Pump, 72, 25, 6, 0},
		{Id::S18_Hail, Family::Shotgun, Feature::Auto, 61, 21, 7, 0},
		{Id::VX79_Kestrel, Family::Rifle, Feature::Plain, 54, 24, 5, 0},
		{Id::R16_Citadel, Family::Rifle, Feature::Long, 61, 24, 5, 0},
		{Id::R22_Lynx, Family::Rifle, Feature::Bullpup, 42, 26, 6, 0},
		{Id::R44_Jackal, Family::Rifle, Feature::Heavy, 48, 23, 7, 0},
		{Id::R61_Merlin, Family::Rifle, Feature::Optic, 55, 21, 5, 13},
		{Id::R70_Apex, Family::Rifle, Feature::Bullpup, 48, 30, 5, 16},
		{Id::M7_Ranger, Family::Sniper, Feature::Bolt, 70, 25, 5, 26},
		{Id::M50_Titan, Family::Sniper, Feature::Heavy, 87, 34, 8, 37},
		{Id::M12_Oracle, Family::Sniper, Feature::Auto, 64, 27, 6, 24},
		{Id::M40_Rail, Family::Sniper, Feature::Long, 75, 23, 6, 30},
		{Id::L60_Forge, Family::Support, Feature::Heavy, 62, 28, 9, 0}
	};

	inline const Profile* Find(Id Weapon)
	{
		for (const Profile& P : Profiles)
		{
			if (P.Id == Weapon) { return &P; }
		}
		return nullptr;
	}

	// The writer lofts between two cross sections with independent heights,
	// allowing bevels, tapered housings and sloping cheek rests in the same mesh.
	template <typename Writer>
	void Sculpt(const Profile& P, Writer& W)
	{
		using F = Finish;
		const float N = P.Nose, Tail = P.Tail, Width = P.Width;
		const auto Body = [&](float A, float B, float Y, float Z1, float Z2,
			float Width1, float Width2, float Height1, float Height2, F Material)
		{
			W.Loft(A, B, Y, Z1, Z2, Width1, Width2, Height1, Height2, 8, true, Material);
		};
		const auto Tube = [&](float A, float B, float Y, float Z, float R1, float R2, F Material)
		{
			W.Loft(A, B, Y, Z, Z, R1*2, R2*2, R1*2, R2*2, 24, false, Material);
		};
		const auto Grip = [&](float X, float Y)
		{
			Body(X-5, X+2, Y, -5,-3, Width*.76f,Width*.72f, 11,10, F::Rubber);
			for (int I=0; I<3; ++I)
			{
				Body(X-4, X+1, Y, -8.0f+I*2,-7.3f+I*2, Width*.84f,Width*.81f,.7f,.7f,F::Body);
			}
			Body(X+1, X+10,Y,-6,-5.7f,1,1,.9f,.9f,F::Steel);
			Body(X+9,X+11,Y,-4,-1,1,1,4,3,F::Steel);
		};
		if (P.Kind == Family::Pistol)
		{
			const auto Pistol = [&](float Y)
			{
				Grip(0,Y);
				Body(-Tail,N-2,Y,.5f,.6f, Width,Width*.78f,4,3,F::Body);
				Body(-Tail,N-1,Y,3.4f,3.3f,Width,Width*.9f,3,3.2f,F::Steel);
				Tube(N-2,N,Y,3.4f,1.1f,1.1f,F::Rubber);
				const int Ribs = P.Style == Feature::Heavy ? 7 : 4;
				for (int I=0; I<Ribs; ++I)
				{
					Body(-Tail+I*.85f,-Tail+I*.85f+.4f,Y,3.4f,3.4f,Width+.2f,Width+.2f,3,3,F::Rubber);
				}
				Body(N-3,N-2,Y,5.4f,5.4f,.7f,.7f,.8f,.8f,F::Rubber);
				if (P.Style == Feature::Shroud) { Tube(N-1,N+7,Y,3.4f,1.8f,1.8f,F::Body); }
			};
			Pistol(0);
			if (P.Style == Feature::Twin) { Pistol(-22); }
			return;
		}

		const bool Sniper = P.Kind == Family::Sniper;
		const bool Shotgun = P.Kind == Family::Shotgun;
		const bool Support = P.Kind == Family::Support;
		const bool Bullpup = P.Style == Feature::Bullpup || P.Style == Feature::TopFeed;
		const float ReceiverEnd = N * (Sniper ? .36f : .48f);
		const float ForeEnd = N * (Sniper ? .57f : .73f);
		Grip(0,0);
		Body(-Tail,-6,0,-1,1,Width*.92f,Width*.66f,10,4,F::Body);
		Body(-Tail-1,-Tail+.6f,0,-1,-1,Width,Width,10,10,F::Rubber);
		if (Sniper || Bullpup) { Body(-Tail+2,-6,0,3.7f,3.2f,Width*.88f,Width*.75f,3,2,F::Rubber); }
		Body(-6,ReceiverEnd,0,2.6f,3.1f,Width,Width,7,6,F::Body);
		Tube(ReceiverEnd-2,N,0,4,Sniper ? 1.8f : 1.6f,Sniper ? 1.4f : 1.25f,F::Steel);
		Body(ReceiverEnd-2,ForeEnd,0,2,2,Width*.94f,Width*.72f,5,4,F::Body);

		if (Shotgun)
		{
			Tube(ReceiverEnd-2,N-5,0,.5f,1.5f,1.45f,F::Steel);
			Body(ReceiverEnd-4,ForeEnd+3,0,-.2f,.2f,Width,Width,4,4,F::Rubber);
		}
		if (!Shotgun || P.Style == Feature::Auto)
		{
			const float MagX = Bullpup ? -15.0f : 11.0f;
			if (Support) { Body(3,19,0,-5,-5,12,12,12,12,F::Rubber); }
			else if (P.Style == Feature::TopFeed) { Body(-14,23,0,6.8f,6.8f,7,7,2.7f,2.7f,F::Steel); }
			else { Body(MagX,MagX+7,0,-4,-6,Width*.67f,Width*.67f,Sniper ? 8 : 13,Sniper ? 8 : 14,F::Steel); }
		}
		const int Ribs = Shotgun ? 9 : 6;
		for (int I=0; I<Ribs; ++I)
		{
			const float X = ReceiverEnd+(ForeEnd-ReceiverEnd)*I/Ribs;
			const float RibWidth = Width*(1.0f-.2f*I/Ribs);
			Body(X,X+.7f,0,Shotgun ? .3f : 2,Shotgun ? .3f : 2,RibWidth,RibWidth,Shotgun ? 4.8f : 5.4f,Shotgun ? 4.8f : 5.4f,F::Rubber);
		}
		const float Muzzle = P.Style == Feature::Shroud ? N-13 : N-4;
		Tube(Muzzle,N+1,0,4,P.Style == Feature::Heavy ? 2.7f : 2,2,F::Rubber);
		if (P.Optic > 0)
		{
			const float A = -7, B = A+P.Optic;
			for (float X : {A+4,B-5})
			{
				Body(X,X+2.4f,0,7,7,2.2f,2.2f,3,3,F::Steel);
				Tube(X,X+2.4f,0,10.5f,2.6f,2.6f,F::Rubber);
			}
			Tube(A,B,0,10.5f,2.1f,2.1f,F::Steel);
			Tube(A-4,A+2,0,10.5f,3.0f,2.1f,F::Rubber);
			Tube(B-5,B+2,0,10.5f,2.1f,P.Style == Feature::Heavy ? 4.5f : 3.3f,F::Body);
			Tube(A-4.2f,A-4,0,10.5f,2.5f,2.5f,F::Lens);
			Body(A+P.Optic*.45f,A+P.Optic*.45f+3,0,13,13,4,4,3,3,F::Rubber);
		}
		else
		{
			Body(-3,0,0,6.8f,6.8f,2.5f,2.5f,2,2,F::Steel);
			Body(ForeEnd-2,ForeEnd,0,6,6,1,1,3.5f,3.5f,F::Steel);
		}
		if (P.Id == Id::M50_Titan)
		{
			// Stepped cheek pad and scalloped side panels on the Titan's green chassis.
			Body(-Tail+4,-12,0,5.4f,4.5f,6.5f,5.0f,2.4f,2.5f,F::Rubber);
			for (float Side : {-1.0f,1.0f})
			{
				Body(1,ReceiverEnd-3,Side*3.9f,2.5f,2.8f,.55f,.55f,3.8f,2.1f,F::Body);
				for (int I=0; I<4; ++I)
				{
					const float X = ReceiverEnd + 2.0f + I*3.7f;
					Body(X,X+2.3f,Side*(3.7f-I*.16f),2.4f,2.8f,.4f,.4f,1.3f,1.0f,F::Rubber);
				}
			}
			Body(-3,3,4.4f,3.5f,.6f,1.7f,2.4f,1.9f,2.4f,F::Steel);
			for (float X : {-10.f,-8.8f,-7.6f}) { Tube(X,X+.55f,0,10.5f,3.0f,3.0f,F::Body); }
			Tube(N-7,N-.4f,0,4,2.65f,2.65f,F::Body);
			Tube(N+.9f,N+1.2f,0,4,1.05f,1.05f,F::Rubber);
		}
		if (P.Id == Id::M50_Titan || Support)
		{
			for (float Side : {-1.0f,1.0f})
			{
				Body(ForeEnd-8,ForeEnd+10,Side*3,-.5f,-2,1.1f,1.1f,2,2,F::Steel);
			}
		}
	}
}
