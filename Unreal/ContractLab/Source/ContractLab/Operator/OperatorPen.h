#pragma once
#include "CoreMinimal.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"

/** Draws the HUD in units of a 1080-high screen, with sharp text at any resolution. */
struct FOperatorPen {
    UCanvas* Canvas;
    float S,W,H;        // Pixels per unit, then screen size in units.
    explicit FOperatorPen(UCanvas* C):Canvas(C),S(C->ClipY/1080.f),W(C->ClipX/S),H(1080){}

    static const FLinearColor& Ink(){static const FLinearColor C(.94f,.96f,.97f);return C;}
    static const FLinearColor& Soft(){static const FLinearColor C(.62f,.68f,.72f);return C;}
    static const FLinearColor& Warn(){static const FLinearColor C(1,.27f,.2f);return C;}
    static const FLinearColor& Alert(){static const FLinearColor C(1,.80f,.22f);return C;}
    static FLinearColor Plate(float A=.62f){return FLinearColor(.008f,.012f,.018f,A);}
    static FLinearColor Team(int32 T){return T==0?FLinearColor(.16f,.50f,1.f):T==1?FLinearColor(1.f,.40f,.06f):Ink();}

    /** The team's colour made light enough for thin text. */
    static FLinearColor Tone(int32 T){return T==0?FLinearColor(.42f,.70f,1.f):T==1?FLinearColor(1.f,.68f,.28f):Ink();}
    /** Grenades in the order of AOperatorGrenade::EKind, about 45 units high at a scale of 1. */
    void Grenade(float X,float Y,int32 Kind,const FLinearColor& Ink,float Alpha=1,float K=1) const{
        static const FLinearColor Bands[]={FLinearColor(.9f,.95f,1),FLinearColor(.6f,.66f,.72f),FLinearColor(.45f,.7f,.3f),FLinearColor(1,.45f,.12f)};FLinearColor Band=Bands[Kind&3];Band.A=Alpha;
        auto B=[&](float L,float T,float Wide,float High,const FLinearColor& C){Box(X+L*K,Y+T*K,Wide*K,High*K,C);};auto P=[&](float L,float T){return FVector2D(X+L*K,Y+T*K);};
        if(Kind==2){Diamond(X,Y+4*K,23*K,Ink);B(-15,-10,30,28,Ink);B(-15,1,30,6,Band);B(-6,-26,12,14,Ink);Line(P(6,-24),P(20,-8),Ink,4*K);}
        else if(Kind==3){B(-11,-8,22,34,Ink);B(-5,-22,10,14,Ink);Triangle(P(-9,-20),P(9,-20),P(2,-38),Band);}
        else{B(-12,-16,24,42,Ink);B(-12,-4,24,9,Band);B(-7,-26,14,10,Ink);Line(P(7,-24),P(19,-6),Ink,4*K);}
    }
    /** The kit: a bag with a handle and a cross. */
    void Bag(float X,float Y,const FLinearColor& Ink,float K=1) const{
        Box(X-28*K,Y-14*K,56*K,38*K,Ink);Frame(X-12*K,Y-25*K,24*K,13*K,Ink,4*K);Box(X-28*K,Y+1*K,56*K,4*K,Plate(1));Box(X-8*K,Y-3*K,16*K,12*K,Plate(1));Box(X-4*K,Y+1*K,8*K,4*K,Ink);   // A toolbox.
    }

    void Box(float X,float Y,float Wide,float High,const FLinearColor& C) const{
        // Whole pixels, so thin lines never blur or vanish.
        const float L=FMath::RoundToFloat(X*S),T=FMath::RoundToFloat(Y*S);
        FCanvasTileItem Item(FVector2D(L,T),FVector2D(FMath::Max(1.f,FMath::RoundToFloat((X+Wide)*S)-L),FMath::Max(1.f,FMath::RoundToFloat((Y+High)*S)-T)),C);
        Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
    }
    void Frame(float X,float Y,float Wide,float High,const FLinearColor& C,float T=2) const{Box(X,Y,Wide,T,C);Box(X,Y+High-T,Wide,T,C);Box(X,Y+T,T,High-2*T,C);Box(X+Wide-T,Y+T,T,High-2*T,C);}
    void Line(const FVector2D& A,const FVector2D& B,const FLinearColor& C,float T=2) const{
        FCanvasLineItem Item(A*S,B*S);Item.SetColor(C);Item.LineThickness=FMath::Max(1.f,T*S);Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
    }
    void Triangle(const FVector2D& A,const FVector2D& B,const FVector2D& C,const FLinearColor& Color) const{
        FCanvasTriangleItem Item(A*S,B*S,C*S,GWhiteTexture);Item.SetColor(Color);Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
    }
    void Diamond(float X,float Y,float R,const FLinearColor& C) const{Triangle({X-R,Y},{X,Y-R},{X+R,Y},C);Triangle({X-R,Y},{X+R,Y},{X,Y+R},C);}
    void Bar(float X,float Y,float Wide,float High,float Part,const FLinearColor& C) const{Box(X,Y,Wide,High,FLinearColor(1,1,1,.13f));if(Part>0)Box(X,Y,Wide*FMath::Min(Part,1.f),High,C);}

    /** Size is the height of the letters' line in units. Align 0 left, .5 centre, 1 right. Returns the width. */
    float Text(const FString& V,float X,float Y,float Size,const FLinearColor& C,float Align=0,bool bBold=true) const{
        if(V.IsEmpty())return 0;
        const FSlateFontInfo Font=Face(Size,bBold);const float Wide=Measure(V,Size,bBold);
        FCanvasTextItem Item(FVector2D(FMath::RoundToFloat((X-Wide*Align)*S),FMath::RoundToFloat(Y*S)),FText::FromString(V),Font,C);
        if(C.GetLuminance()>.12f)Item.EnableShadow(FLinearColor(0,0,0,.75f*C.A),FVector2D(1,1)*FMath::Max(1.f,1.4f*S));
        Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);return Wide;
    }
    float Measure(const FString& V,float Size,bool bBold=true) const{
        if(!FSlateApplication::IsInitialized()||!FSlateApplication::Get().GetRenderer())return V.Len()*Size*.4f;
        return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(V,Face(Size,bBold)).X/S;
    }
private:
    FSlateFontInfo Face(float Size,bool bBold) const{
        // Canvas text needs a font object. These are made once, from the two files the game ships with.
        static UFont* Faces[2]={};
        if(!Faces[0])for(int32 I=0;I<2;++I){
            Faces[I]=NewObject<UFont>();Faces[I]->AddToRoot();Faces[I]->FontCacheType=EFontCacheType::Runtime;
            Faces[I]->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(TEXT("Face"),FPaths::ProjectContentDir()/(I?TEXT("Operator/Fonts/BarlowCondensed-SemiBold.ttf"):TEXT("Operator/Fonts/BarlowCondensed-Medium.ttf")),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        }
        return FSlateFontInfo(Faces[bBold],FMath::Max(6.f,Size*S*.62f),TEXT("Face"));
    }
};
