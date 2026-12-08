// Copyright Glassline. All Rights Reserved.

using UnrealBuildTool;

public class GlasslineEditorTarget : TargetRules
{
	public GlasslineEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("Glassline");
	}
}
