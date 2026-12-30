#include "arm17.h"
#include "elbowreal_logic.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace dlvr;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"line %d failed %s\n",__LINE__,#c); std::exit(1); } } while (0)

static bool nearValue(float a, float b) { return std::fabs(a-b) < 1.e-6f; }

static void reach()
{
    for (int t=-1; t<=123; ++t) {
        CHECK(arm17::SingleWeapon(t) == (t==12 || t==13 || t==18));
    }
    CHECK(arm17::FollowCap(.02f,4,0)==.02f);
    CHECK(arm17::FollowCap(.07f,4,1)==.07f);
    CHECK(arm17::FollowCap(.02f,0,1)==.02f);
    CHECK(nearValue(arm17::FollowCap(.02f,4,.5f),.03f));
    CHECK(nearValue(arm17::FollowCap(0,30,1),.10f));
    CHECK(arm17::FollowCap(0,4,std::numeric_limits<float>::quiet_NaN())==0);

    // Calibrated pipe arm. Start from the unshifted pose for every solve.
    constexpr float length=.2813f+.2601f;
    for (int manual=0; manual<=8; ++manual) {
        const float manualM=manual*.01f;
        const float cap=arm17::FollowCap(manualM,4,1);
        for (int mm=-100; mm<=390; ++mm) {
            const float extra=mm*.001f;
            float s[3]{1,1,1}, dw[3];
            const float wrist[3]{1-.6f*(length+extra),1+.8f*(length+extra),1};
            const float moved=arm17::Slide(s,wrist,length,manualM,dw);
            for (int i=0; i<3; ++i) { s[i]+=dw[i]; }
            const float assist=cap>manualM ? arm17::Slide(s,wrist,length,cap-moved,dw) : 0.f;
            if (cap>manualM) { for (int i=0; i<3; ++i) { s[i]+=dw[i]; } }
            const float expected=std::fmin(std::fmax(extra,0.f),std::fmax(.04f,manualM));
            CHECK(nearValue(moved+assist,expected));
            CHECK(nearValue(s[0],1.f-.6f*expected) && nearValue(s[1],1.f+.8f*expected) && s[2]==1.f);
        }
    }
    float s[3]{}, dw[3]{1,1,1};
    const float bad[3]{std::numeric_limits<float>::infinity(),1,0};
    CHECK(!arm17::Slide(s,bad,length,.04f,dw));
    CHECK(!dw[0] && !dw[1] && !dw[2]);
}

static void elbow()
{
    const float cost=arm17::ElbowCost(.5409f,.5414f,1.f);
    CHECK(cost > .00014f && cost <= .00015f);
    CHECK(!arm17::ElbowCost(.4900f,.5414f,1.f));
    CHECK(!arm17::ElbowCost(.5409f,.5414f,0.f));
    CHECK(nearValue(arm17::ElbowCost(.5409f,.5414f,.5f),cost*.5f));

    // A near-straight arm leaves the elbow a 12 mm circle around the
    // shoulder-to-wrist line. Approximate the two infeasible Build 16 turns.
    constexpr float L=.2813f, r=.012f, rad=.01745329252f;
    const float a=std::sqrt(L*L-r*r);
    const float s[3]{}, dir[3]{1,0,0}, cam[3]{a,.169f,0};
    const float u[3]{a/L,-r*std::cos(64*rad)/L,r*std::sin(64*rad)/L};
    const float out[3]{-.405f,std::sqrt(1.f-.405f*.405f),0};
    const float v[3]{a/L,r*std::cos(53*rad)/L,r*std::sin(53*rad)/L};
    float face, side;
    auto swivel=[&](const float* axis, float minFace, float minSide, float price) {
        return std::fabs(elbowreal::ElbowClearTurnDeg(s,axis,dir,L,cam,minFace,out,minSide,
                                                      minSide!=0,&face,&side,price));
    };
    CHECK(swivel(u,.2f,0,0) >= 62 && nearValue(face,.181f));
    CHECK(swivel(u,.2f,0,cost) < 25 && face >= .174f);
    CHECK(swivel(v,0,-.10f,0) >= 51 && side < -.10f);
    CHECK(swivel(v,0,-.10f,cost) < 10 && side >= -.108f);
    // When any turn clears both, keep the original minimum angle exactly.
    const float clearFace=swivel(u,.180f,0,0);
    CHECK(clearFace>25 && clearFace==swivel(u,.180f,0,cost) && face>=.180f);
    const float clearSide=swivel(v,.10f,-.104f,0);
    CHECK(clearSide>10 && clearSide==swivel(v,.10f,-.104f,cost) && side>=-.104f);
}

int main()
{
    reach();
    elbow();
    std::puts("Build 17 weapon shoulder and elbow checks passed");
}
