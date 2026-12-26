using UnrealBuildTool;
using System.Collections.Generic;

public class TheaterCommandTarget : TargetRules
{
	public TheaterCommandTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("TheaterCommand");

		// As the editor's target beside this one, and for the same reason: no line-by-line debugging notes in the object
		// files, which would take gigabytes of the Mac's disk. Nothing builds this target but the stand-alone trial
		// (Tools/standalone/package.sh, 25 December 2026); the Play icon builds the editor's.
		DebugInfo = DebugInfoMode.None;
	}
}
