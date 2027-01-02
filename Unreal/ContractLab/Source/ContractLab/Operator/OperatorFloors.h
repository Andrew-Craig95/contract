#pragma once

// A purely visual address. No job, team, random draw or map layout enters it.
// Replicate the address as a single byte so a late join never sees half an update.
namespace OperatorFloors {
constexpr int Floors=18, SwapBit=32, RiseCm=690;
enum class District { Freight, Conservatory, Exchange, Archive, Crown };
constexpr int Address(int round,bool swap=false){
    return round>=1&&round<=Floors?round+(swap?SwapBit:0):0;
}
constexpr int Number(int address){
    const int n=address&~SwapBit;
    return n>=1&&n<=Floors?n:0;
}
constexpr int Height(int address){return Number(address)?(Number(address)-1)*RiseCm:0;}
constexpr District Theme(int address){
    const int n=Number(address);
    if(!n||n>12)return District::Crown;
    return District(((n-1)/3+((address&SwapBit)?2:0))%4);
}
constexpr const char* Name(District district){
    switch(district){
    case District::Freight:return "Freight";
    case District::Conservatory:return "Conservatory";
    case District::Exchange:return "Exchange";
    case District::Archive:return "Archive";
    case District::Crown:return "Crown";
    }
    return "";
}
enum Surface { Haze, Glass, Structure, Ceramic, Stripe, Light, Count };
struct RGB {float R,G,B;};
constexpr RGB Palette(District district,Surface surface){
    // Unlit, linear RGB. Keep the city light enough to separate dark silhouettes.
    constexpr RGB tones[][Count]={
        {{.49f,.60f,.68f},{.18f,.29f,.38f},{.10f,.17f,.23f},{.60f,.65f,.65f},{.66f,.26f,.095f},{1.75f,.98f,.49f}},
        {{.54f,.68f,.69f},{.16f,.33f,.35f},{.09f,.20f,.21f},{.73f,.76f,.67f},{.15f,.50f,.36f},{1.06f,1.85f,1.34f}},
        {{.65f,.57f,.53f},{.33f,.28f,.29f},{.18f,.14f,.17f},{.78f,.65f,.48f},{.65f,.36f,.14f},{2.0f,1.52f,.74f}},
        {{.48f,.50f,.66f},{.21f,.24f,.36f},{.12f,.14f,.24f},{.63f,.68f,.82f},{.42f,.38f,.69f},{1.29f,1.20f,2.f}},
        {{.64f,.75f,.85f},{.28f,.42f,.57f},{.15f,.24f,.36f},{.87f,.86f,.75f},{.73f,.54f,.26f},{2.f,1.82f,1.33f}}
    };
    return tones[int(district)][surface];
}
}
