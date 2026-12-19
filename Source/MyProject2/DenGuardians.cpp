#include "GoblinDen.h"
#include "Components/StaticMeshComponent.h"

// Telegraph first. The same radius drives the warning and the damage check.
void AGoblinDenMode::Field(FVector P,int Kind,float Wait,float Life,float Radius)
{
    P.Z=0;
    if(!CanStand(P,35) || Fields.Num()>=18) return;
    Ring(P,Radius,Kind==0?TEXT("Cold"):Kind==1?TEXT("Briar"):Kind==2?TEXT("Spark"):TEXT("Jade"),Wait);
    Fields.Add({P,Wait,Life,Radius,Kind});
}

void AGoblinDenMode::GuardianCast(FDenFoe& E)
{
    const bool Rage=E.Health<=E.Maximum*.5f;
    const int Beat=E.Pattern%3;
    const FVector Across(-E.Aim.Y,E.Aim.X,0);
    const FVector Target=HeroPosition;
    if(Level==0)
    {
        if(Beat==0)
        {
            Hatch=Rage?4:2; RaidTimer=E.Phase;
            for(int I=-1;I<=1;++I) Field(Target+Across*I*221,0,E.Phase,3.8f,115);
            SendNotice(TEXT("Brood call  /  Dodge the web"),1.4f);
        }
        else if(Beat==1) SendNotice(TEXT("Venom fan  /  Sidestep"),1.35f);
        else
        {
            Field(Target,3,E.Phase,4,184);
            if(Rage) Field(Target+E.Aim*310,3,E.Phase+.35f,3,145);
            SendNotice(TEXT("Venom pool  /  Move out"),1.4f);
        }
    }
    else if(Level==1)
    {
        if(Beat==0)
        {
            // A broken wall leaves a full dodge lane through the middle.
            for(int I:{-3,-2,-1,1,2,3}) Field(Target+Across*(I*153),1,E.Phase,3,81);
            SendNotice(TEXT("Thorn wall  /  Keep to the gap"),1.4f);
        }
        else if(Beat==1)
        {
            Field(Target,1,E.Phase,1.9f,Rage?210:164);
            SendNotice(TEXT("Binding roots  /  Roll free"),1.35f);
        }
        else
        {
            Field(E.Position,1,E.Phase,1.4f,315);
            SendNotice(TEXT("Life drain  /  Leave the roots"),1.5f);
        }
    }
    else
    {
        if(Beat==0)
        {
            for(int I=0;I<(Rage?7:5);++I)
                Field(E.Position+E.Aim*(160+I*184),2,E.Phase+I*.14f,2,105);
            SendNotice(TEXT("Lava fissure  /  Dodge sideways"),1.5f);
        }
        else if(Beat==1)
        {
            Field(Target,2,E.Phase,1,163);
            for(int I=0;I<4;++I) Field(Target+Across.RotateAngleAxis(I*90, FVector::UpVector)*360,2,E.Phase+.27f+I*.12f,1,135);
            SendNotice(TEXT("Meteor shower  /  Keep moving"),1.5f);
        }
        else
        {
            for(int I=0;I<8;++I)
                Field(E.Position+E.Aim.RotateAngleAxis(I*45,FVector::UpVector)*455,2,E.Phase,2.3f,Rage?146:112);
            SendNotice(TEXT("Furnace vents  /  Find a gap"),1.5f);
        }
    }
}

void AGoblinDenMode::UpdateFields(float Delta)
{
    SlowTime=FMath::Max(0.f,SlowTime-Delta);
    if(BossDefeated){Hatch=0; SlowTime=0;}
    // Spawn outside the enemy iteration, at most one per frame.
    if(Hatch>0 && (RaidTimer-=Delta)<=0)
    {
        const FVector Home=Center(Layout->Boss);
        const FVector P=Home+FVector::ForwardVector.RotateAngleAxis(Hatch*111,FVector::UpVector)*775;
        RaidTimer=.23f; --Hatch;
        if(CanStand(P,46) && FVector::Dist2D(P,HeroPosition)>240)
        {
            AddEnemy(0,P,true);
            auto& Child=Foes.Last();
            Child.Alert=true; Child.Health=Child.Maximum=16; Child.Recovery=.36f;

        }
    }
    for(int I=Fields.Num()-1;I>=0;--I)
    {
        auto& H=Fields[I];
        if(BossDefeated || (H.Visual && (H.Life-=Delta)<=0))
        {
            if(H.Visual) H.Visual->Destroy();
            Fields.RemoveAtSwap(I);continue;
        }
        if(!H.Visual)
        {
            if((H.Wait-=Delta)>0) continue;
            H.Visual=Group(TEXT("Guardian hazard"),H.P);
            const FName Glow=H.Kind==0?TEXT("Cold"):H.Kind==1?TEXT("Briar"):H.Kind==2?TEXT("Spark"):TEXT("Jade");
            Piece(H.Visual,TEXT("NearTell"),Glow,H.P+FVector(0,0,15),FVector(H.Radius,H.Radius,120),FRotator::ZeroRotator,false);
            if(H.Kind==0)
            {
                for(float Scale:{.35f,.68f})
                    Piece(H.Visual,TEXT("NearTell"),TEXT("Ivory"),H.P+FVector(0,0,13),FVector(H.Radius*Scale,H.Radius*Scale,50),FRotator::ZeroRotator,false);
                for(int J=0;J<4;++J)
                    Piece(H.Visual,TEXT("Block"),Glow,H.P+FVector(0,0,12),FVector(H.Radius*2,4,2),FRotator(0,J*45,0),false);
            }
            else if(H.Kind==1)
                Piece(H.Visual,TEXT("RootSpur"),NAME_None,H.P,FVector(H.Radius*.75,H.Radius*.75,62),FRotator::ZeroRotator,false);
            else
            {
                Piece(H.Visual,TEXT("Cylinder"),H.Kind==2?TEXT("Rust"):TEXT("DarkWater"),H.P+FVector(0,0,5),FVector(H.Radius*1.86,H.Radius*1.86,6),FRotator::ZeroRotator,false);
                for(int J=0;J<6;++J)
                {
                    const FVector Ray=FVector::ForwardVector.RotateAngleAxis(J*137,FVector::UpVector);
                    Piece(H.Visual,TEXT("ImpactChip"),Glow,H.P+Ray*(H.Radius*(.15+.12*J))+FVector(0,0,12),FVector(27,12,10+J*5),Ray.Rotation(),false);
                }
            }
            Burst(H.P+FVector(0,0,27),Glow,8,240);
        }
        if(DashTime>0 || FVector::Dist2D(H.P,HeroPosition)>H.Radius || OpenFraction(H.P,HeroPosition)<1) continue;
        if(H.Kind==0 || H.Kind==1) SlowTime=.23f;
        if(H.Kind!=0 && Invulnerable<=0)
        {
            const float Before=Health;
            Hurt(H.Kind==2?16:9,H.P,Level==0 ? TEXT("venom") : Level==1 ? TEXT("binding roots") : TEXT("ember fire"));
            if(H.Kind==1 && Before>Health)
                for(auto& E:Foes) if(E.Type==3 && E.Health>0) E.Health=FMath::Min(E.Maximum,E.Health+5);
            if(Screen!=1) return;
        }
    }
}
