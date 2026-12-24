using UnrealBuildTool;
using System.Collections.Generic;

public class TheaterCommandEditorTarget : TargetRules
{
	public TheaterCommandEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("TheaterCommand");

		// No line-by-line debugging notes in the object files: nobody steps through this game in a debugger, and with
		// them the working files of one build take 5.7 GB of the Mac's disk instead of about 230 MB (measured on
		// 24 December 2026). A crash report still names the functions, but no longer the line. To get the lines back
		// for one build: Build.sh ... -ForceDebugInfo.
		DebugInfo = DebugInfoMode.None;
	}
}
