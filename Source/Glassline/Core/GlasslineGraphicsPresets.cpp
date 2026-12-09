#include "Core/GlasslineGraphicsPresets.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "RHI.h"
#include "RenderUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogGlasslineRendering, Log, All);

EGlasslineGraphicsPreset UGlasslineGraphicsPresetLibrary::ActivePreset = EGlasslineGraphicsPreset::Visual;

namespace GlasslineCVarUtil
{
	void SetIntCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByCode);
		}
	}

	void SetFloatCVar(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByCode);
		}
	}

	int32 GetIntCVar(const TCHAR* Name, int32 DefaultVal = -1)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			return Var->GetInt();
		}
		return DefaultVal;
	}

	float GetFloatCVar(const TCHAR* Name, float DefaultVal = 0.0f)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			return Var->GetFloat();
		}
		return DefaultVal;
	}
}

FString FGlasslineRenderingDiagnostics::ToDiagnosticSummary() const
{
	return FString::Printf(
		TEXT("Preset=%s | Output=%dx%d | ScreenPct=%.1f%% | DGIMethod=%d | ReflMethod=%d | LumenHWRT_CVar=%d | RT_CVar=%d | RHISupportsRT=%s | RuntimeRTEnabled=%s | VSM=%s | Nanite=%s | MaxFPS=%.1f | RHI=%s (%s)"),
		*PresetName,
		OutputResolution.X,
		OutputResolution.Y,
		ScreenPercentage,
		DynamicGlobalIlluminationMethod,
		ReflectionMethod,
		LumenHardwareRayTracingCVar,
		RayTracingCVar,
		bRHISupportsRayTracing ? TEXT("true") : TEXT("false"),
		bIsRayTracingEnabledRuntime ? TEXT("true") : TEXT("false"),
		bVirtualShadowMaps ? TEXT("true") : TEXT("false"),
		bNaniteEnabled ? TEXT("true") : TEXT("false"),
		MaxFPS,
		*RHIName,
		*RHIAdapterName);
}

void UGlasslineGraphicsPresetLibrary::ApplyPreset(EGlasslineGraphicsPreset Preset, bool bUncapFPSForBenchmark)
{
	ActivePreset = Preset;

	const bool bUltra = Preset == EGlasslineGraphicsPreset::VisualUltra;
	const bool bVisual = bUltra || Preset == EGlasslineGraphicsPreset::Visual || Preset == EGlasslineGraphicsPreset::VisualHardwareLumen;
	// Reset shared quality state when switching away from low or performance modes.
	GlasslineCVarUtil::SetIntCVar(TEXT("r.AntiAliasingMethod"), 4);
	GlasslineCVarUtil::SetIntCVar(TEXT("r.Nanite"), 1);
	GlasslineCVarUtil::SetIntCVar(TEXT("r.VSync"), bVisual && !bUncapFPSForBenchmark ? 1 : 0);
	GlasslineCVarUtil::SetIntCVar(TEXT("r.Streaming.PoolSize"), bUltra ? 4096 : 3072);
	GlasslineCVarUtil::SetIntCVar(TEXT("r.MaxAnisotropy"), bUltra ? 16 : (bVisual ? 8 : 4));
	GlasslineCVarUtil::SetFloatCVar(TEXT("r.TSR.History.ScreenPercentage"), bUltra ? 125.0f : 100.0f);
	GlasslineCVarUtil::SetFloatCVar(TEXT("r.Tonemapper.Sharpen"), bVisual ? 0.25f : 0.12f);

	switch (Preset)
	{
	case EGlasslineGraphicsPreset::Visual:
	case EGlasslineGraphicsPreset::VisualUltra:
	case EGlasslineGraphicsPreset::VisualHardwareLumen:
	{
		const bool bHardware = Preset == EGlasslineGraphicsPreset::VisualHardwareLumen && GRHISupportsRayTracing;
		GlasslineCVarUtil::SetIntCVar(TEXT("r.DynamicGlobalIlluminationMethod"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.ReflectionMethod"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.Reflections.Allow"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.RayTracing"), bHardware ? 1 : 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.HardwareRayTracing"), bHardware ? 1 : 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Shadow.Virtual.Enable"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.ShadowQuality"), bUltra ? 5 : 3);
		GlasslineCVarUtil::SetFloatCVar(TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), bUltra ? 0.5f : 2.0f);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.MipMapLODBias"), 0);
		GlasslineCVarUtil::SetFloatCVar(TEXT("r.ScreenPercentage"), bUltra ? 100.0f : 70.0f);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.VolumetricFog"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.VolumetricFog.GridPixelSize"), bUltra ? 12 : 24);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), bUltra ? 16 : 32);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.Reflections.DownsampleFactor"), bUltra ? 1 : 2);
		GlasslineCVarUtil::SetFloatCVar(TEXT("t.MaxFPS"), bUncapFPSForBenchmark ? 0.0f : 60.0f);
		break;
	}

	case EGlasslineGraphicsPreset::CompetitiveLow:
		GlasslineCVarUtil::SetIntCVar(TEXT("r.DynamicGlobalIlluminationMethod"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.ReflectionMethod"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.Reflections.Allow"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.HardwareRayTracing"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.RayTracing"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Shadow.Virtual.Enable"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.ShadowQuality"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.MipMapLODBias"), 1);
		GlasslineCVarUtil::SetFloatCVar(TEXT("r.ScreenPercentage"), 58.0f);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.VolumetricFog"), 0);
		GlasslineCVarUtil::SetFloatCVar(TEXT("t.MaxFPS"), bUncapFPSForBenchmark ? 0.0f : 120.0f);
		break;

	case EGlasslineGraphicsPreset::Performance:
	default:
		GlasslineCVarUtil::SetIntCVar(TEXT("r.DynamicGlobalIlluminationMethod"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.ReflectionMethod"), 2);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.Reflections.Allow"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Lumen.HardwareRayTracing"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.RayTracing"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.Shadow.Virtual.Enable"), 0);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.ShadowQuality"), 1);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.MipMapLODBias"), 1);
		GlasslineCVarUtil::SetFloatCVar(TEXT("r.ScreenPercentage"), 67.0f);
		GlasslineCVarUtil::SetIntCVar(TEXT("r.VolumetricFog"), 0);
		GlasslineCVarUtil::SetFloatCVar(TEXT("t.MaxFPS"), bUncapFPSForBenchmark ? 0.0f : 120.0f);
		break;
	}

	const FGlasslineRenderingDiagnostics Diag = CollectRenderingDiagnostics();
	UE_LOG(LogGlasslineRendering, Display, TEXT("Applied Preset -> %s"), *Diag.ToDiagnosticSummary());
}

void UGlasslineGraphicsPresetLibrary::ApplyFrameRateCap(float MaxFPS)
{
	const float Sanitized = (MaxFPS <= 1.0f) ? 0.0f : FMath::Clamp(MaxFPS, 30.0f, 240.0f);
	GlasslineCVarUtil::SetFloatCVar(TEXT("t.MaxFPS"), Sanitized);
}

FGlasslineRenderingDiagnostics UGlasslineGraphicsPresetLibrary::CollectRenderingDiagnostics()
{
	FGlasslineRenderingDiagnostics Diag;
	switch (ActivePreset)
	{
	case EGlasslineGraphicsPreset::Visual:
		Diag.PresetName = TEXT("Visual (Software Lumen)");
		break;
	case EGlasslineGraphicsPreset::VisualUltra:
		Diag.PresetName = TEXT("Ultra (Native Resolution Lumen)");
		break;
	case EGlasslineGraphicsPreset::VisualHardwareLumen:
		Diag.PresetName = TEXT("VisualHardwareLumen");
		break;
	case EGlasslineGraphicsPreset::CompetitiveLow:
		Diag.PresetName = TEXT("CompetitiveLow");
		break;
	case EGlasslineGraphicsPreset::Performance:
	default:
		Diag.PresetName = TEXT("Performance");
		break;
	}

	Diag.ScreenPercentage = GlasslineCVarUtil::GetFloatCVar(TEXT("r.ScreenPercentage"), 100.0f);
	Diag.DynamicGlobalIlluminationMethod = GlasslineCVarUtil::GetIntCVar(TEXT("r.DynamicGlobalIlluminationMethod"), 0);
	Diag.ReflectionMethod = GlasslineCVarUtil::GetIntCVar(TEXT("r.ReflectionMethod"), 0);
	Diag.LumenHardwareRayTracingCVar = GlasslineCVarUtil::GetIntCVar(TEXT("r.Lumen.HardwareRayTracing"), 0);
	Diag.RayTracingCVar = GlasslineCVarUtil::GetIntCVar(TEXT("r.RayTracing"), 0);
	Diag.bVirtualShadowMaps = (GlasslineCVarUtil::GetIntCVar(TEXT("r.Shadow.Virtual.Enable"), 0) != 0);
	Diag.bNaniteEnabled = (GlasslineCVarUtil::GetIntCVar(TEXT("r.Nanite"), 1) != 0);
	Diag.MaxFPS = GlasslineCVarUtil::GetFloatCVar(TEXT("t.MaxFPS"), 0.0f);

	Diag.bRHISupportsRayTracing = GRHISupportsRayTracing;
	Diag.bIsRayTracingEnabledRuntime = IsRayTracingEnabled();
	Diag.RHIAdapterName = GRHIAdapterName;
	Diag.RHIName = GDynamicRHI ? GDynamicRHI->GetName() : TEXT("NullRHI");

	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		Diag.OutputResolution = GEngine->GameViewport->Viewport->GetSizeXY();
	}

	return Diag;
}

void UGlasslineGraphicsPresetLibrary::RegisterConsoleCommands()
{
	static bool bRegistered = false;
	if (bRegistered)
	{
		return;
	}
	bRegistered = true;

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("Glassline.Preset.Visual"),
		TEXT("Apply Glassline Visual preset (Software Lumen, 70% internal scale, 60 FPS cap)."),
		FConsoleCommandDelegate::CreateLambda([]() { ApplyPreset(EGlasslineGraphicsPreset::Visual, false); }),
		ECVF_Default);

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("Glassline.Preset.Ultra"),
		TEXT("Apply Glassline Ultra preset (native-resolution Software Lumen, 60 FPS cap)."),
		FConsoleCommandDelegate::CreateLambda([]() { ApplyPreset(EGlasslineGraphicsPreset::VisualUltra, false); }),
		ECVF_Default);

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("Glassline.Preset.Performance"),
		TEXT("Apply Glassline Performance preset (screen-space reflections, 67% internal scale, 120 FPS target)."),
		FConsoleCommandDelegate::CreateLambda([]() { ApplyPreset(EGlasslineGraphicsPreset::Performance, false); }),
		ECVF_Default);

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("Glassline.Preset.VisualHWRT"),
		TEXT("Apply isolated Hardware Lumen comparison preset and log active rendering path."),
		FConsoleCommandDelegate::CreateLambda([]() { ApplyPreset(EGlasslineGraphicsPreset::VisualHardwareLumen, false); }),
		ECVF_Default);

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("Glassline.Preset.CompetitiveLow"),
		TEXT("Apply Glassline CompetitiveLow preset (58% TSR, max FPS)."),
		FConsoleCommandDelegate::CreateLambda([]() { ApplyPreset(EGlasslineGraphicsPreset::CompetitiveLow, false); }),
		ECVF_Default);

	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("Glassline.Preset.DumpDiagnostics"),
		TEXT("Log active Glassline rendering CVars and Metal RHI/Lumen status."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			const FGlasslineRenderingDiagnostics Diag = CollectRenderingDiagnostics();
			UE_LOG(LogGlasslineRendering, Display, TEXT("Diagnostics -> %s"), *Diag.ToDiagnosticSummary());
		}),
		ECVF_Default);
}
