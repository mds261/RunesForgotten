
#include "GoblinDen.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
    UFont* DenTypeface(const TCHAR* Filename, UFont* Default)
    {
        const FString Path = FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")),TEXT("Fonts"),Filename);
        if (!FPaths::FileExists(Path)) return Default;
        UFont* Face = NewObject<UFont>();
        Face->FontCacheType = EFontCacheType::Runtime;
        Face->LegacyFontSize = (Default ? Default->LegacyFontSize : 14) * 2;
        Face->LegacyFontName = TEXT("Regular");
        Face->CompositeFont = FCompositeFont(TEXT("Regular"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        return Face;
    }
}

void ADenHUD::DrawHUD()
{
    Super::DrawHUD();
    AGoblinDenMode* Den = GetWorld()->GetAuthGameMode<AGoblinDenMode>();
    if (!Canvas || !GEngine || !Den || !Den->Layout || Den->Reel) return;

    const float S = FMath::Min(Canvas->SizeX/1440.f, Canvas->SizeY/810.f);
    if (S<=0) return;
    const float W = Canvas->SizeX/S, H = Canvas->SizeY/S;
    const FLinearColor Ivory(.86,.80,.68), Muted(.59,.57,.53), Brass(.72,.54,.31), Line(.46,.35,.23,.74), Ink(.014,.017,.020,.89);
    const FLinearColor Bone(.95,.91,.82), Crimson(.61,.09,.105), Teal(.27,.67,.61), Shadow(.018,.020,.023,.98);
    static TStrongObjectPtr<UFont> BodyFace(DenTypeface(TEXT("seguisb.ttf"),GEngine->GetMediumFont()));
    static TStrongObjectPtr<UFont> TitleFace(DenTypeface(TEXT("georgiab.ttf"),GEngine->GetLargeFont()));
    UFont* Font = BodyFace.Get();
    UFont* Large = TitleFace.Get();
    auto Rect = [&](float X,float Y,float Width,float Height,FLinearColor C) { DrawRect(C,X*S,Y*S,Width*S,Height*S); };
    auto Text = [&](const FString& Copy,float X,float Y,FLinearColor C,float Size=1, bool Display=false)
    {
        UFont* Face = Display ? Large : Font;
        const float Scale = Size*S*(Face==GEngine->GetMediumFont() || Face==GEngine->GetLargeFont() ? 1.f : .5f);
        DrawText(Copy,FLinearColor(.003,.004,.005,.84),(X+1)*S,(Y+2)*S,Face,Scale);
        DrawText(Copy,C,X*S,Y*S,Face,Scale);
    };
    auto ScreenMark = [&](const FVector& World, FVector2D& Out) -> bool
    {
        if (!PlayerOwner) return false;
        if (PlayerOwner->ProjectWorldLocationToScreen(World, Out)) { Out /= S; return true; }
        // Behind the camera: mirror the point through the view so the chevron still picks an edge.
        FVector CamLoc;
        FRotator CamRot;
        PlayerOwner->GetPlayerViewPoint(CamLoc, CamRot);
        const FVector Local = CamRot.UnrotateVector(World-CamLoc);
        const FVector Mirrored = CamLoc+CamRot.RotateVector(FVector(FMath::Max(80.f,-Local.X),-Local.Y,-Local.Z));
        if (!PlayerOwner->ProjectWorldLocationToScreen(Mirrored, Out)) return false;
        Out /= S;
        Out = FVector2D(W,H)-Out;
        return true;
    };
    auto TextWidth = [&](const FString& Copy,float Size=1, bool Display=false)
    {
        float MeasuredX=0, MeasuredY=0;
        UFont* Face = Display ? Large : Font;
        GetTextSize(Copy,MeasuredX,MeasuredY,Face,Size*S*(Face==GEngine->GetMediumFont() || Face==GEngine->GetLargeFont() ? 1.f : .5f));
        return MeasuredX/S;
    };
    auto Centered = [&](const FString& Copy,float X,float Y,FLinearColor C,float Size=1,bool Display=false)
    {
        Text(Copy,X-TextWidth(Copy,Size,Display)*.5f,Y,C,Size,Display);
    };
    const FLinearColor Gold(.98f,.70f,.31f), Bronze(.38f,.22f,.093f), Night(.006,.009,.013,.95);
    const FLinearColor Accents[] = {Gold,FLinearColor(1,.31,.21),FLinearColor(.42,.87,.54),FLinearColor(.39,.78,1)};
    const FLinearColor Accent = Accents[Den->ClassIndex];
    auto Stroke = [&](float X,float Y,float U,float V,FLinearColor C,float T=1.3f)
    {
        DrawLine(X*S,Y*S,U*S,V*S,C,T*S);
    };
    auto Jewel = [&](float X,float Y,float R,FLinearColor C,float T=1.3f)
    {
        for (float D : {-1.f,1.f}) for(float E : {-1.f,1.f}) Stroke(X+D*R,Y,X,Y+E*R,C,T);
    };
    auto Rule = [&](float X,float Y,float Width)
    {
        Rect(X+6,Y,Width-12,1.4f,Line);
        Jewel(X,Y,5,Brass); Jewel(X+Width,Y,5,Brass);
        Rect(X+9,Y-1,24,2.6,Brass); Rect(X+Width-33,Y-1,24,2.6,Brass);
    };
    auto Glyph = [&](int32 Id,float X,float Y,float R,FLinearColor C)
    {
        const float K = R/20;
        auto L = [&](float A,float B,float D,float E,float T=2.5f)
        {
            Stroke(X+A*K,Y+B*K,X+D*K,Y+E*K,C,FMath::Max(1.4f,T*K));
        };
        if (Id==0)
        {
            for(float D : {-1.f,1.f})
            {
                L(0,-21,D*4,-13); L(D*4,-13,D*3,7);
                L(0,7,D*10,7); L(D*10,7,D*13,3);
            }
            L(0,7,0,16,4); Jewel(X,Y+18*K,3*K,C,2*K);
        }
        else if (Id==1)
        {
            for(float D : {-1.f,1.f})
            {
                L(D*16,-17,-D*7,8,3.5); L(D*16,-17,D*7,-12); L(D*7,-12,-D*4,3);
                L(D*2,13,D*13,2); L(D*8,8,D*16,17,4);
            }
        }
        else if (Id==2)
        {
            for(float D : {-1.f,1.f})
            {
                L(-10,19*D,2,D*14); L(2,D*14,10,0);
                L(-10,D*19,-13,0,1.4f); L(13,6*D,20,0);
            }
            L(-20,0,20,0);
        }
        else if (Id==3)
        {
            Jewel(X,Y-8*K,8*K,C,2.6*K); L(0,0,0,21,3);
            for(float D : {-1.f,1.f}) { L(0,7,D*13,-5); L(D*13,-5,D*13,-14); }
            L(0,-11,0,-5,3);
        }
        else if (Id==4)
        {
            for(float D : {-1.f,1.f}) { L(-16,14*D,-4,0,4); L(0,14*D,12,0,4); }
        }
        else if (Id==5)
        {
            L(0,-19,-12,7,4); L(-12,7,4,1,4); L(4,1,-2,19,4); L(-2,19,14,-8,4); L(14,-8,1,-3,4);
        }
        else
        {
            for(float D : {-1.f,1.f})
            {
                L(0,-16,D*8,-16,4); L(D*5,-16,D*5,-6); L(D*5,-6,D*13,2);
                L(D*13,2,D*10,14); L(D*10,14,0,16);
            }
            L(-11,5,11,5,3);
        }
    };
    auto Panel = [&](float X,float Y,float Width,float Height,FLinearColor Fill)
    {
        Rect(X-2,Y-2,Width+4,Height+4,FLinearColor(.002,.003,.004,.51));
        Rect(X,Y,Width,Height,Fill);
        Rect(X,Y,Width,1.35f,Line); Rect(X,Y+Height-1,Width,1.35f,Line);
        if (Height<35) return;
        for (float D : {0.f,1.f}) for(float E : {0.f,1.f})
        {
            const float U = X+D*Width,V=Y+E*Height;
            Stroke(U,V,U+(1-2*D)*19,V,Brass,2);
            Stroke(U,V,U,V+(1-2*E)*9,Brass,2);
            Stroke(U+(1-2*D)*9,V,U,V+(1-2*E)*9,Line);
        }
    };
    auto Bar = [&](float X,float Y,float Width,float Height,float Ratio,FLinearColor Color)
    {
        const float Fill = FMath::Clamp(Ratio,0.f,1.f)*Width;
        Rect(X-2,Y-2,Width+4,Height+4,Bronze);
        Rect(X-1,Y-1,Width+2,Height+2,FLinearColor(.028,.018,.018));
        Rect(X,Y,Fill,Height,Color);
        Rect(X,Y,Fill,Height*.4f,FLinearColor(1,.81,.54,.13));
        Rect(X,Y+Height*.69f,Fill,Height*.31f,FLinearColor(.006,.003,.002,.4));
        if (Fill>2) Rect(X+Fill-2,Y,2,Height,Bone);
        if (Height>=10) for(int32 I=1;I<5;I++)
            Rect(X+Width*I*.2f,Y,1.7f,Height*.43f,Night);
    };
    auto Banner = [&](float X,float Y,float Width,const FString& Label,bool Hot)
    {
        Panel(X,Y,Width,59,Hot ? FLinearColor(.38,.195,.062) : FLinearColor(.18,.091,.035));
        Rect(X+2,Y+2,Width-4,25,FLinearColor(1,.66,.31,.085));
        Rect(X+10,Y+5,Width-20,1,Bronze);
        Rect(X+10,Y+53,Width-20,1,Bronze);
        for(float D : {-1.f,1.f})
        {
            float U = X+Width*.5f+D*(Width*.5f-28);
            Jewel(U,Y+29,7,Gold,1.7f); Jewel(U,Y+29,2,Gold,2);
        }
        Centered(Label,X+Width*.5f,Y+17,Bone,1.18f);
    };
    auto Map = [&](float X,float Y,float Size,bool Full)
    {
        const bool Known = Den->SecretOpen;
        const float MapW = Full ? Den->Layout->Width*Size : 17*Size;
        const float MapH = Full ? Den->Layout->Height*Size : 11*Size;
        Panel(X-12,Y-36,MapW+24,MapH+55,Ink);
        Text(Full ? TEXT("EXPEDITION ATLAS") : TEXT("ATLAS     /     TAB"),X,Y-27,Brass,Full ? 1.0f : .80f);
        const FIntPoint Player = AGoblinDenMode::Tile(Den->HeroPosition);
        const FIntPoint Origin = Full ? FIntPoint(0,0) :
            FIntPoint(FMath::Clamp(Player.X-8,0,Den->Layout->Width-17),FMath::Clamp(Player.Y-5,0,Den->Layout->Height-11));
        for (int32 Row=0; Row<(Full?Den->Layout->Height:11); Row++)
            for (int32 Col=0; Col<(Full?Den->Layout->Width:17); Col++)
            {
                const FIntPoint Cell = Origin+FIntPoint(Col,Row);
                const uint8 Kind = Den->Layout->Cells[Cell.Y*Den->Layout->Width+Cell.X];
                if (Kind==0 || Kind>=5 || ((Kind==3 || Kind==4) && !Known)) continue;
                const bool Seen = Den->Explored.Contains(Cell);
                if (!Seen && !Full) continue;
                Rect(X+Col*Size,Y+Row*Size,Size-1,Size-1,Seen ? FLinearColor(.27,.275,.26) : FLinearColor(.075,.082,.084));
            }
        auto Mark = [&](FIntPoint Cell,FLinearColor Color,float Scale=1)
        {
            FIntPoint Loc = Cell-Origin;
            if (Loc.X<0 || Loc.X>=(Full?Den->Layout->Width:17) || Loc.Y<0 || Loc.Y>=(Full?Den->Layout->Height:11)) return;
            const float Pad = Size*(1-Scale)*.5f;
            Rect(X+Loc.X*Size+Pad,Y+Loc.Y*Size+Pad,Size*Scale-1,Size*Scale-1,Color);
        };
        for (const FDenNest& Nest : Den->Nests)
        {
            const FIntPoint Cell = AGoblinDenMode::Tile(Nest.Center);
            if (Nest.Health>0 && (Full || Den->Explored.Contains(Cell))) Mark(Cell,Crimson,Full?1.35:.75);
        }
        for (const FDenFoe& Foe : Den->Foes)
        {
            if (Foe.Health<=0 || !Foe.Alert) continue;
            const FIntPoint Cell = AGoblinDenMode::Tile(Foe.Position);
            if (Cell.X<0 || Cell.Y<0 || Cell.X>=Den->Layout->Width || Cell.Y>=Den->Layout->Height) continue;
            if (!Full && !Den->Explored.Contains(Cell)) continue;
            Mark(Cell,FLinearColor(.86f,.17f,.13f,.9f),.55f);
        }
        for (const FDenTrapCell& Trap : Den->Layout->Traps) if (Den->Explored.Contains(Trap.Cell)) Mark(Trap.Cell,Brass,.65);
        for(const auto& Find:Den->Finds)
        {
            if(Find.Taken || Find.Kind==EFindKind::Wall || (Find.Cell.X<5 && !Den->Explored.Contains(Find.Cell))) continue;
            if(Find.Kind==EFindKind::Key && Full) Mark(Find.Cell,Gold,1.95);
            else if(Den->Explored.Contains(Find.Cell)) Mark(Find.Cell,Find.Kind==EFindKind::Waystone?Teal:Gold,1.12);
        }
        if (Full || Den->GateOpen || Den->Explored.Contains(Den->Layout->Gate)) Mark(Den->Layout->Gate,Den->GateOpen ? Teal : Brass,1.55);
        if (Known && !Den->CacheOpen) Mark(Den->Layout->Cache,Brass,.8);
        if (Den->BossDefeated) Mark(Den->Layout->Exit,Teal);
        Mark(Player,Bone,Full?1.6:1);
    };

    if (Den->Screen==0)
    {
        const float X = FMath::Clamp(W*.056f,52.f,122.f), Y = (H-810)*.5f;
        const float Mid = X+220;
        for (int32 I=0;I<180;I++)
        {
            const float T = FMath::SmoothStep(0.f,1.f,I/179.f);
            const float A = FMath::RoundToFloat((X+280+I*2.3f)*S)/S;
            const float B = FMath::RoundToFloat((X+280+(I+1)*2.3f)*S)/S;
            if (!I) Rect(0,0,A,H,Night);
            Rect(A,0,B-A,H,FLinearColor(.006,.009,.013,.95*(1-T)));
        }
        float MX=0,MY=0;
        const bool Cursor = PlayerOwner && PlayerOwner->GetMousePosition(MX,MY);
        MX=MX/S-X; MY=MY/S-Y;
        auto Over = [&](float T,float B) { return Cursor && MX>=0 && MX<440 && MY>=T && MY<=B; };
        Centered(TEXT("T H R E E    F I R E S"),Mid,Y+80,Gold,1.16);
        for(float D : {-1.f,1.f}) Rule(Mid+D*159-48,Y+93,96);
        const float TitleSize = FMath::Min(4.65f,435.f/TextWidth(TEXT("GOBLIN DEN"),1,true));
        Centered(TEXT("GOBLIN DEN"),Mid,Y+111,Bone,TitleSize,true);
        Rule(X+4,Y+196,432);
        Centered(TEXT("C H O O S E   Y O U R   C H A M P I O N"),Mid,Y+230,Muted,.92f);
        for(int32 I=0;I<4;I++)
        {
            const float U=X+55+I*110, V=Y+312;
            const bool Chosen = Den->ClassIndex==I;
            const bool Hover = Over(268,356) && FMath::FloorToInt(MX/110)==I;
            const FLinearColor Hue = Chosen ? Accent : Hover ? Bone : Brass;
            if (Chosen)
            {
                for(int32 J=-38;J<=38;J++)
                {
                    const float DX=39-FMath::Abs(J);
                    const float Row=FMath::RoundToFloat((V+J)*S)/S;
                    Rect(U-DX,Row,DX*2,FMath::RoundToFloat((V+J+1)*S)/S-Row,FLinearColor(Hue.R,Hue.G,Hue.B,.11));
                }
                Jewel(U,V,46,Hue,1.6);
                Jewel(U,V+46,4,Hue,3);
            }
            Jewel(U,V,39,Chosen || Hover ? Hue : Line,Chosen ? 2.6f : 1.4f);
            Glyph(I,U,V,Chosen ? 22 : 18,Hue);
        }
        Centered(AGoblinDenMode::ClassName(Den->ClassIndex),Mid,Y+382,Bone,2.26,true);
        const TCHAR* Roles[] = {TEXT("Greatsword    /    Guard Cut"),TEXT("Twin knives    /    Shadow Step"),
            TEXT("Longbow    /    Arrow Fan"),TEXT("Spell staff    /    Hex Lance")};
        const TCHAR* Hints[] = {TEXT("Time Guard Cut to parry and earn a counter."),TEXT("Step through foes to cut them from behind."),
            TEXT("Draw to pierce or use the fan to repel foes."),TEXT("Break a hex with a lance to chain frost.")};
        Centered(Roles[Den->ClassIndex],Mid,Y+434,Accent,1.16);
        Centered(Hints[Den->ClassIndex],Mid,Y+470,Ivory,1.03);
        if(Den->ConfirmNew)
        {
            Panel(X,Y+416,440,259,Night);
            Centered(TEXT("Replace saved expedition?"),Mid,Y+437,Gold,1.22);
            Centered(TEXT("Current progress will be lost."),Mid,Y+481,Ivory,1.02);
            Banner(X,Y+542,440,TEXT("Y  /  RB     Replace and start"),Over(542,601));
        }
        else Banner(X,Y+542,440,Den->FoundSave ? TEXT("ENTER  /  A     Continue") : TEXT("ENTER  /  A     New game"),Over(542,601));
        if (Den->FoundSave)
        {
            Panel(X,Y+615,440,50,Over(615,665) ? Bronze : Ink);
            Centered(Den->ConfirmNew ? TEXT("ESC  /  B      Cancel") : TEXT("N  /  Y      New game"),Mid,Y+627,Ivory,1.11);
        }
        Rule(X+4,Y+705,432);
        Centered(TEXT("A  /  D     or     D-pad     to change champion"),Mid,Y+727,Muted,.95);
        return;
    }
    if(Den->InHall && (Den->Screen==1 || Den->Screen==3))
    {
        const int32 Near=Den->NearPortal();
        const int32 Next=Den->Lit+(Den->HasSeal(Den->Lit)?1:0);
        Panel(W*.5f-224,10,448,47,Night);
        Centered(TEXT("Hall of Three Fires"),W*.5f,16,Bone,1.58,true);

        for(int32 I=0;I<3;I++)
        {
            const float X=W*.5f+(I-1)*199;
            const bool Have=Den->HasSeal(I);
            Panel(X-97,61,194,36,Ink);
            Jewel(X-76,79,7,Have ? Gold : Line,Have ? 4 : 2);
            Centered(Den->Artifact(I),X+8,67,Have ? Gold : Muted,1);
        }
        for(int32 I=0;I<3;I++)
        {
            FVector2D P;
            if(!PlayerOwner || !PlayerOwner->ProjectWorldLocationToScreen(Den->Portal(I)+FVector(0,-30,371),P)) continue;
            const float X=P.X/S,Y=104.f;
            const bool Active=I<=Den->Lit;
            Panel(X-130,Y,260,60,Near==I ? FLinearColor(.14,.074,.029,.94) : Night);
            Centered(Den->StageName(I),X,Y+6,Bone,1.13,true);
            const FString State=Active ? (Den->HasSeal(I) ? FString(TEXT("CLEARED   /   REVISIT")) : FString::Printf(TEXT("FLOOR  %d / 5"),Den->Checkpoints[I]+1)) :
                FString(I==Next ? TEXT("Offer ") : TEXT("Requires "))+Den->Artifact(I-1);
            Centered(State,X,Y+33,I==Next ? Gold : Active ? Teal : Muted,.93);
        }
        {   // fourth portal (Runes Forgotten): the Gauntlet
            FVector2D P;
            if(PlayerOwner && PlayerOwner->ProjectWorldLocationToScreen(Den->Portal(4)+FVector(0,-20,270),P))
            {
                const float X=P.X/S,Y=P.Y/S-30;
                Panel(X-110,Y,220,52,Near==4 ? FLinearColor(.14,.074,.029,.94) : Night);
                Centered(TEXT("The Gauntlet"),X,Y+5,Bone,1.08,true);
                Centered(TEXT("EXPLORE"),X,Y+30,Teal,.9);
            }
        }
        FString Hint;
        if(Near==4) Hint=TEXT("R  /  A     Enter the Gauntlet");
        else if(Near>=0 && Near<=Den->Lit) Hint=FString(TEXT("R  /  A     Enter "))+Den->StageName(Near);
        else if(Near==Next) Hint=FString(TEXT("R  /  A     Offer the "))+Den->Artifact(Next-1);
        else if(Next==3) Hint=TEXT("Bring the Ember Star to the central seal");
        else if(Next>Den->Lit) Hint=FString(TEXT("Bring the "))+Den->Artifact(Den->Lit)+TEXT(" to ")+Den->StageName(Next);
        else Hint=FString(TEXT("Approach "))+Den->StageName(Next)+TEXT(" to seek the ")+Den->Artifact(Next);
        if(Den->NoticeTime>0) Hint=Den->Notice;
        Panel(W*.5f-322,H-91,644,59,Night);
        Centered(Hint,W*.5f,H-75,Gold,1.17);
        if(Den->Screen==3)
        {
            Panel(W*.5f-327,H*.5f-116,654,232,Night);
            Centered(TEXT("The guardian seals"),W*.5f,H*.5f-97,Bone,1.48,true);
            for(int32 I=0;I<3;I++)
                Centered(FString(Den->StageName(I))+TEXT("      /      ")+Den->Artifact(I)+TEXT("      /      ")+(Den->HasSeal(I)?TEXT("Claimed"):TEXT("Unclaimed")),W*.5f,H*.5f-48+I*35,Den->HasSeal(I)?Teal:Ivory,1.03);
            Centered(TEXT("TAB   /   VIEW      Return to the hall"),W*.5f,H*.5f+73,Brass,.94);
        }
        return;
    }
    // World-space feedback belongs behind the atlas, objective, boss and skill panels.
    if (Den->Screen==1 && Den->ShowPops)
    {
        for (const FDenPop& Entry : Den->Pops)
        {
            FVector2D At;
            if (!PlayerOwner || !PlayerOwner->ProjectWorldLocationToScreen(Entry.World,At)) continue;
            At /= S;
            if (At.X < -90 || At.X > W+90 || At.Y < -60 || At.Y > H+60) continue;
            const float Age = 1.f-Entry.Life/Entry.Total;
            const float Fade = FMath::Clamp(Entry.Life/(Entry.Total*.45f),0.f,1.f);
            FLinearColor C = Entry.Color;
            C.A *= Fade;
            Centered(Entry.Text,At.X,At.Y,C,Entry.Scale*(.7f+.3f*FMath::SmoothStep(0.f,.12f,Age)));
        }
    }
    if (Den->DamagePulse>0)
    {
        const float Intensity = Den->DamagePulse*.85f*(Den->ReducedFlash ? .3f : 1.f);
        for (int32 I=0;I<8;I++)
        {
            const FLinearColor Flash(.35,.014,.025,Intensity*(1.f-I/8.f)*.45f);
            Rect(0,I*4,W,4,Flash); Rect(0,H-I*4-4,W,4,Flash);
        }
    }
    if (Den->Screen==1 && !Den->InHall && Den->Health < Den->MaxHealth*.35f)
    {
        const float Low = 1.f-Den->Health/(Den->MaxHealth*.35f);
        const float Pulse = Den->ReducedFlash ? .32f : .58f+.42f*FMath::Abs(FMath::Sin(Den->Clock*3.6f));
        const float A = Low*Pulse*.46f;
        for (int32 I=0;I<10;I++)
        {
            const FLinearColor Edge(.42f,.02f,.03f,A*(1.f-I/10.f)*.5f);
            Rect(0,I*5,W,5,Edge); Rect(0,H-I*5-5,W,5,Edge);
            Rect(I*5,0,5,H,Edge); Rect(W-I*5-5,0,5,H,Edge);
        }
    }
    if (Den->Screen==1 && !Den->InHall && Den->HurtMark>0)
    {
        // A chevron around the champion points back at whatever just hit them.
        const FVector Threat = Den->HurtFrom-Den->HeroPosition;
        FVector2D HeroP, FoeP;
        if (!Threat.IsNearlyZero(1.f) &&
            ScreenMark(Den->HeroPosition+FVector(0,0,60),HeroP) &&
            ScreenMark(Den->HeroPosition+Threat.GetSafeNormal2D()*1500+FVector(0,0,60),FoeP))
        {
            const float Angle = FMath::Atan2(FoeP.Y-HeroP.Y,FoeP.X-HeroP.X);
            const float Fade = FMath::Clamp(Den->HurtMark/.9f,0.f,1.f);
            const float Radius = FMath::Min(W,H)*.16f;
            const FLinearColor DirColor(.95f,.13f,.10f,Fade*Fade*.9f);
            const FVector2D Tip(HeroP.X+FMath::Cos(Angle)*(Radius+17),HeroP.Y+FMath::Sin(Angle)*(Radius+17));
            for (float Side : {-1.f,1.f})
            {
                const float Wing = Angle+Side*.52f;
                Stroke(HeroP.X+FMath::Cos(Wing)*Radius,HeroP.Y+FMath::Sin(Wing)*Radius,Tip.X,Tip.Y,DirColor,3.4f);
            }
        }
    }
    if (Den->Screen==1 && !Den->InHall && Den->Layout)
    {
        // A pulsing gold chevron on the frame edge keeps the current objective in view.
        FVector2D Mark;
        const FVector Goal = AGoblinDenMode::Center(Den->ObjectiveCell());
        if (ScreenMark(Goal+FVector(0,0,90),Mark))
        {
            const float HalfW = W*.5f, HalfH = H*.5f;
            const bool Inside = Mark.X>110 && Mark.X<W-90 && Mark.Y>115 && Mark.Y<H-200;
            if (!Inside)
            {
                const FVector2D From(HalfW,HalfH);
                const FVector2D Delta = Mark-From;
                if (!Delta.IsNearlyZero())
                {
                    float Reach = 1.e9f;
                    if (Delta.X > KINDA_SMALL_NUMBER) Reach = FMath::Min(Reach,(HalfW-90)/Delta.X);
                    if (Delta.X < -KINDA_SMALL_NUMBER) Reach = FMath::Min(Reach,(HalfW-110)/-Delta.X);
                    if (Delta.Y > KINDA_SMALL_NUMBER) Reach = FMath::Min(Reach,(HalfH-200)/Delta.Y);
                    if (Delta.Y < -KINDA_SMALL_NUMBER) Reach = FMath::Min(Reach,(HalfH-115)/-Delta.Y);
                    const FVector2D At = From+Delta*Reach;
                    const float Angle = FMath::Atan2(Delta.Y,Delta.X);
                    const float Pulse = .72f+.28f*FMath::Abs(FMath::Sin(Den->Clock*4.2f));
                    const FVector2D Tip = At+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*15;
                    for (float Side : {-1.f,1.f})
                    {
                        const float Wing = Angle+Side*.6f;
                        Stroke(At.X+FMath::Cos(Wing)*12,At.Y+FMath::Sin(Wing)*12,Tip.X,Tip.Y,FLinearColor(.98f,.70f,.31f,Pulse),3.2f);
                    }
                    Stroke(At.X-FMath::Cos(Angle)*11,At.Y-FMath::Sin(Angle)*11,At.X,At.Y,FLinearColor(.98f,.70f,.31f,Pulse*.4f),2.2f);
                }
            }
        }
    }
    if(!Den->InHall)
    {
    Panel(28,27,328,108,Night);
    Text(FString::Printf(TEXT("DEPTH   %02d / 03          RELICS   %d / 6"),Den->Level+1,
        FMath::CountBits(static_cast<uint64>(Den->Relics))),47,39,Brass,.86);
    if(Den->IsExpedition())
        Text(FString::Printf(TEXT("%d-%d   %s"),Den->Level+1,Den->FloorIndex+1,Den->FloorTitle()),46,63,Bone,1.28,true);
    else Text(AGoblinDenMode::StageName(Den->Level),46,63,Bone,1.5,true);
    Jewel(53,111,6,Gold,2);
    Text(Den->Objective(),70,98,Ivory,1.02);
    if (Den->Screen==1 || Den->Screen==2) Map(W-199,64,9.5f,false);

    if(Den->CounterTime>0 || Den->CounterStrike)
    {
        const TCHAR* Rewards[]={TEXT("Breaking sweep"),TEXT("Lunging strike"),TEXT("Piercing shot"),TEXT("Hex lance")};
        Panel(28,H-185,402,51,Night);
        Text(FString(TEXT("COUNTER   /   "))+Rewards[Den->ClassIndex],45,H-176,Gold,1.1);
        Bar(44,H-146,370,4,Den->CounterStrike ? 1.f : Den->CounterTime/1.45f,Gold);
    }
    Panel(28,H-125,402,98,Night);
    Jewel(80,H-76,36,Line);
    Jewel(80,H-76,31,Accent,1.6);
    Glyph(Den->ClassIndex,80,H-76,17,Accent);
    Text(AGoblinDenMode::ClassName(Den->ClassIndex),130,H-114,Bone,1.08,true);
    const FString HP = FString::Printf(TEXT("%d / %d"),FMath::CeilToInt(Den->Health),FMath::RoundToInt(Den->MaxHealth));
    Text(HP,411-TextWidth(HP,.98f),H-113,Ivory,.98);
    Bar(131,H-82,279,13,Den->Health/Den->MaxHealth,Den->Health/Den->MaxHealth<.25f ? FLinearColor(.93,.055,.018) : FLinearColor(.53,.021,.038));
    Bar(131,H-55,279,8,Den->Fury*.01f,Den->Fury>=100 ? Gold : FLinearColor(.72,.34,.056));
    if (Den->ClassIndex<2 && Den->ComboGrace>0)
        for (int32 I=0;I<3;I++)
        {
            const bool Lit = I <= Den->Combo;
            const FLinearColor Hue = !Lit ? Line : I==2 ? Gold : Accent;
            Jewel(139+I*19,H-36,5,Hue,Lit ? 2.6f : 1.3f);
        }

    const FString Counts[] = {Den->Dash>0 ? FString::Printf(TEXT("%.1fs"),Den->Dash) : TEXT(""),
        Den->Skill>0 ? FString::Printf(TEXT("%.1fs"),Den->Skill) : TEXT(""),
        Den->Fury<100 ? FString::Printf(TEXT("%d%%"),FMath::FloorToInt(Den->Fury)) : TEXT(""),
        FString::Printf(TEXT("x%d"),Den->Tonics)};
    const TCHAR* Keys[] = {TEXT("SPACE / B"),TEXT("F / RB"),TEXT("Q / Y"),TEXT("E / LB")};
    const TCHAR* Skills[] = {TEXT("Guard Cut"),TEXT("Shadow Step"),TEXT("Arrow Fan"),TEXT("Hex Lance")};
    const TCHAR* Finishers[] = {TEXT("Sundering"),TEXT("Requiem"),TEXT("Briar Rain"),TEXT("Eclipse")};
    const TCHAR* Abilities[] = {TEXT("Dodge"),Skills[Den->ClassIndex],Finishers[Den->ClassIndex],TEXT("Tonic")};
    if (Den->RunScore>0 || Den->Streak>1)
    {
        Panel(W-498,H-186,470,42,Night);
        const FString Slain = FString::Printf(TEXT("SLAIN   %d"),Den->RunSlain);
        const FString Total = FString::Printf(TEXT("SCORE   %d"),Den->RunScore);
        Text(Slain,W-480,H-177,Ivory,.95f);
        Centered(Total,W-263,H-177,Brass,.95f);
        if (Den->Streak>1)
        {
            const FString Chain = FString::Printf(TEXT("CHAIN   %d"),Den->Streak);
            Text(Chain,W-46-TextWidth(Chain,.98f),H-177,Gold,.98f);
            Bar(W-196,H-158,150,3,Den->StreakClock/6.f,Gold);
        }
    }
    Panel(W-498,H-136,470,109,Night);
    for (int32 I=0;I<4;I++)
    {
        const float X=W-437+I*116, Y=H-100;
        const bool Ready = I==3 ? Den->Tonics>0 : Counts[I].IsEmpty();
        const FLinearColor Hue = !Ready ? Muted : I==1 ? Accent : I==2 ? Gold : I==3 ? Teal : Ivory;
        if (I) Rect(X-58,Y-20,1,78,Line);
        const float IconX = I==3 ? X-14 : X;
        Jewel(IconX,Y,24,Ready ? Hue : Line,1.5);
        if (Ready || I==3) Glyph(I==0 ? 4 : I==1 ? Den->ClassIndex : I+3,IconX,Y,14,Hue);
        if (!Counts[I].IsEmpty()) Centered(Counts[I],I==3 ? X+24 : X,Y-10,Hue,.87);
        Centered(Abilities[I],X,Y+26,Ready ? Bone : Muted,.94);
        Centered(Keys[I],X,Y+48,Brass,.81);
    }
    if (Den->Screen==1)
    {
        if (Den->DrawingBow)
        {
            const float Draw = Den->BowDraw/.72f;
            Panel(26,H-175,184,39,Ink);
            Text(Draw>=.82f ? TEXT("PIERCING SHOT") : TEXT("DRAWING BOW"),42,H-169,Draw>=.82f ? Brass : Ivory,.72);
            Bar(42,H-148,152,4,Draw,Brass);
        }
        for (const FDenNest& Nest : Den->Nests)
        {
            const bool Open = Nest.Exposed > 0;
            if (Nest.Health<=0 || (!Open && Nest.Flinch<=0) ||
                FVector::DistSquared2D(Den->HeroPosition,Nest.Center)>FMath::Square(820.f) ||
                Den->OpenFraction(Den->HeroPosition,Nest.Center)<1.f) continue;
            FVector2D P;
            if (!PlayerOwner || !PlayerOwner->ProjectWorldLocationToScreen(Nest.Center+FVector(0,0,190),P)) continue;
            P /= S;
            if (P.X<68 || P.X>W-68 || P.Y<88 || P.Y>H-120) continue;
            Panel(P.X-55,P.Y,110,Open ? 27 : 12,Ink);
            if (Open) Centered(TEXT("HEART EXPOSED"),P.X,P.Y+2,Brass,.66);
            Bar(P.X-48,P.Y+(Open ? 20 : 4),96,4,Nest.Health/Nest.Maximum,Open ? Brass : Crimson);
        }
        for (const FDenFoe& Foe : Den->Foes)
        {
            if(Foe.Type==5 && Foe.Alert && Foe.Health>0 && PlayerOwner &&
                FVector::DistSquared2D(Den->HeroPosition,Foe.Position)<FMath::Square(890.f) &&
                Den->OpenFraction(Foe.Position,Den->HeroPosition)>=1.f)
            {
                FVector2D Mark;
                if(PlayerOwner->ProjectWorldLocationToScreen(Foe.Position+FVector(0,0,284),Mark))
                {
                    Centered(Foe.Phase>0 ? TEXT("CANTOR   /   TOLL") : TEXT("ASH CANTOR"),Mark.X,Mark.Y,Foe.Phase>0 ? Gold : Bone,.8);
                    Bar(Mark.X-53,Mark.Y+21,106,4,Foe.Health/Foe.Maximum,Crimson);
                }
            }
            if (Foe.Type==4 && Foe.Alert && Foe.Health>0 && PlayerOwner &&
                FVector::DistSquared2D(Den->HeroPosition,Foe.Position)<FMath::Square(1060.f) &&
                Den->OpenFraction(Foe.Position,Den->HeroPosition)>=1.f)
            {
                const bool Warning = Foe.Phase>0 && Foe.RushLeft>0;
                const bool WorldLane = Foe.Lane.Num()>0 && Foe.Lane[0] && Foe.Lane[0]->IsVisible();
                const FLinearColor Ember(.91,.14,.033,.77);
                if (Warning && !WorldLane)
                {
                    const FVector Start=Foe.Position+FVector(0,0,9);
                    const FVector Side(-Foe.Aim.Y,Foe.Aim.X,0);
                    float Length=0;
                    while (Length<Foe.RushLeft && Den->CanStand(Foe.Position+Foe.Aim*(Length+20),55)) Length+=20;
                    Length=FMath::Min(Length,Foe.RushLeft);
                    auto Ground = [&](float A,float B,float C,float D,float Thickness)
                    {
                        FVector2D U,V;
                        if (PlayerOwner->ProjectWorldLocationToScreen(Start+Foe.Aim*A+Side*B,U) &&
                            PlayerOwner->ProjectWorldLocationToScreen(Start+Foe.Aim*C+Side*D,V))
                        {
                            DrawLine(U.X,U.Y,V.X,V.Y,FLinearColor(.08,.006,.002,.7),S*(Thickness+1.7f));
                            DrawLine(U.X,U.Y,V.X,V.Y,Ember,S*Thickness);
                        }
                    };
                    for (float D : {-1.f,1.f})
                    {
                        Ground(0,D*97,Length,D*97,2.5f);
                        for(float I=70;I<Length;I+=105) Ground(I-20,D*26,I,0,2.4f);
                    }
                }
                FVector2D P;
                if (!PlayerOwner->ProjectWorldLocationToScreen(Foe.Position+FVector(0,0,278),P)) continue;
                P/=S;
                if (P.Y<184 && P.X>W-300) P.Y=189;
                if (P.X<89 || P.X>W-89 || P.Y<25 || P.Y>H-175) continue;
                const bool Open = Foe.Recovery>0;
                const TCHAR* Cue = Open ? TEXT("EXPOSED") : Warning ? TEXT("CHARGE") :
                    Foe.Phase>0 ? TEXT("CLEAVE") : Foe.Health<Foe.Maximum*.4f ? TEXT("ENRAGED") : TEXT("BERSERKER");
                Rect(P.X-86,P.Y-3,172,36,Night);
                Centered(FString(TEXT("IRONJAW   /   "))+Cue,P.X,P.Y,Open ? Teal : Foe.Phase>0 ? Gold : Bone,.8);
                Bar(P.X-79,P.Y+23,158,5,Foe.Health/Foe.Maximum,Open ? Teal : Crimson);
            }
            if (Foe.Type!=3 || !Foe.Alert || Foe.Health<=0) continue;
            const float Width = FMath::Min(492.f,W*.42f);
            const float X = (W-Width)*.5f;
            const TCHAR* Name[] = {TEXT("Rootvein Broodmother"),TEXT("Bramble Crown"),TEXT("The Last Ember")};
            Panel(X,28,Width,66,Ink);
            Centered(Name[Den->Level],W*.5f,36,Bone,1.04,true);
            const FString Pct = FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100.f*Foe.Health/FMath::Max(1.f,Foe.Maximum)));
            Text(Pct,X+Width-16-TextWidth(Pct,.78f),58,Muted,.78f);
            Bar(X+17,75,Width-34,8,Foe.Health/Foe.Maximum,Crimson);
        }
        if (Den->NoticeTime>0)
        {
            const float Width=FMath::Clamp(TextWidth(Den->Notice,.95f)+40,230.f,W-30);
            Panel((W-Width)*.5f,108,Width,41,Ink);
            Centered(Den->Notice,W*.5f,117,Ivory,.95);
        }
        auto Near = [&](FIntPoint At,float Radius) { return FVector::Dist2D(Den->HeroPosition,AGoblinDenMode::Center(At))<Radius; };
        const TCHAR* Prompt = Den->FindPrompt();
        if (!Den->SecretOpen && Near(Den->Layout->Secret,385)) Prompt = TEXT("R  /  A     Inspect fractured stone");
        else if (Den->SecretOpen && !Den->CacheOpen && Near(Den->Layout->Cache,225)) Prompt = TEXT("R  /  A     Open the reliquary");
        else if (!Den->OathLit && Near(Den->Layout->Oath,208)) Prompt = TEXT("R  /  A     Kindle the oath fire");
        if (Prompt)
        {
            const float Width = TextWidth(Prompt,.92f)+34;
            Panel((W-Width)*.5f,H-170,Width,36,Ink);
            Centered(Prompt,W*.5f,H-163,Ivory,.92);
        }
    }

    }
    if (Den->Screen>=2 && Den->Screen!=6)
    {
        Rect(0,0,W,H,FLinearColor(.012,.014,.018,.74));
        if (Den->Screen==3)
        {
            const float Size = FMath::Min3(22.f,(H-115)/Den->Layout->Height,(W-330)/Den->Layout->Width);
            const float X = (W-Den->Layout->Width*Size-250)*.5f, Y=(H-Den->Layout->Height*Size)*.5f;
            Map(X,Y,Size,true);
            Panel(X+Den->Layout->Width*Size+25,Y-36,241,Den->Layout->Height*Size+55,Ink);
            Text(TEXT("THE DESCENT"),X+Den->Layout->Width*Size+41,Y-22,Brass,.95);
            Text(TEXT("White    Champion"),X+Den->Layout->Width*Size+41,Y+25,Ivory,.85);
            Text(TEXT("Red        Nest"),X+Den->Layout->Width*Size+41,Y+53,Crimson,.85);
            Text(TEXT("Gold       Keys / spoils"),X+Den->Layout->Width*Size+41,Y+81,Brass,.85);
            Text(TEXT("Teal        Gate / warp"),X+Den->Layout->Width*Size+41,Y+109,Teal,.85);
            if(Den->IsExpedition())
            {
                const float Info=X+Den->Layout->Width*Size+41;
                Text(TEXT("Cross both wings"),Info,Y+161,Bone,1);
                Text(TEXT("Take the two large gold"),Info,Y+194,Ivory,.82);
                Text(TEXT("keys and break nests."),Info,Y+215,Ivory,.82);
                Text(TEXT("Look for cracked stone."),Info,Y+251,Brass,.82);
                Text(TEXT("Spend gold at the statue"),Info,Y+285,Ivory,.82);
                Text(TEXT("in the central hall."),Info,Y+306,Ivory,.82);
                Text(TEXT("R / A   Interact"),Info,Y+354,Teal,.85);
                Text(TEXT("Wheel   Adjust zoom"),Info,Y+380,Muted,.82);
            }
            Text(TEXT("TAB  /  VIEW   Close atlas"),X+Den->Layout->Width*Size+41,Y+Den->Layout->Height*Size-16,Muted,.72);
            return;
        }
        const float X=(W-534)*.5f, Y=(H-294)*.5f;
        Panel(X,Y,534,294,Shadow);
        const TCHAR* Title = Den->Screen==2 ? TEXT("Expedition paused") : Den->Screen==4 ? TEXT("The dungeon claims you") : TEXT("The three fires are lit");
        Centered(Title,W*.5f,Y+32,Bone,1.54,true);
        if (Den->Screen==4 && !Den->Fate.IsEmpty())
            Centered(FString::Printf(TEXT("Fell to  %s"),*Den->Fate),W*.5f,Y+66,Muted,.95f);
        Rule(X+35,Y+91,464);
        if (Den->Screen==2)
        {
            Banner(X+36,Y+110,462,TEXT("ENTER  /  A     Resume expedition"),false);
            Centered(Den->InHall ? TEXT("TAB  /  VIEW   Guardian seals") : TEXT("TAB  /  VIEW   Open the atlas"),W*.5f,Y+180,Ivory,1.04);
            Centered(TEXT("M  /  Y   Title"),W*.5f,Y+214,Muted,.90);
            Centered(FString(Den->QuietCamera ? TEXT("F8  shake off") : TEXT("F8  shake on"))+TEXT("     ")+(Den->ShowPops ? TEXT("F9  numbers on") : TEXT("F9  numbers off")),W*.5f,Y+246,Muted,.86);
            Centered(Den->ReducedFlash ? TEXT("F10  reduced flash on") : TEXT("F10  reduced flash off"),W*.5f,Y+274,Muted,.82);
        }
        else
        {
            Banner(X+36,Y+110,462,Den->Screen==4 ? TEXT("ENTER  /  A     Retry dungeon") : TEXT("ENTER  /  A     Return to title"),false);
            Centered(FString::Printf(TEXT("Relics attuned   %d / 6"),FMath::CountBits(static_cast<uint64>(Den->Relics))),W*.5f,Y+192,Brass,.98);
            const int32 Minutes = FMath::FloorToInt(Den->RunTime/60.f);
            const int32 Seconds = FMath::FloorToInt(Den->RunTime)%60;
            Centered(FString::Printf(TEXT("Slain %d      Best chain %d      Time %02d:%02d"),Den->RunSlain,Den->TopStreak,Minutes,Seconds),W*.5f,Y+226,Ivory,.95f);
            Centered(FString::Printf(TEXT("Score %d      Best %d"),Den->RunScore,FMath::Max(Den->RunScore,Den->TopScore)),W*.5f,Y+258,Gold,1.06f);
        }
    }
}


