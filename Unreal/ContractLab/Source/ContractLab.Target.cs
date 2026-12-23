using UnrealBuildTool;
using System.Collections.Generic;
public class ContractLabTarget : TargetRules {
    public ContractLabTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("ContractLab");
    }
}
