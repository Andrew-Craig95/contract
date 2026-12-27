using UnrealBuildTool;
public class ContractLab : ModuleRules {
    public ContractLab(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] {"AIModule","GameplayTasks","PhysicsCore","ProceduralMeshComponent","Core","CoreUObject","Engine","InputCore","NetCore","Slate","SlateCore"});
    }
}
