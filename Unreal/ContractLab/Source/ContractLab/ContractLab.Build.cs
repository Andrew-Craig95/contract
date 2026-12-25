using UnrealBuildTool;
public class ContractLab : ModuleRules {
    public ContractLab(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] {"AIModule","GameplayTasks","PhysicsCore","AnimationCore","Core","CoreUObject","Engine","InputCore","Json","NetCore","RenderCore","Slate","SlateCore"});
    }
}
