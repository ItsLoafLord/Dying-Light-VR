#include "reach20.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace dlvr;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"line %d failed %s\n",__LINE__,#c); std::exit(1); } } while (0)

static bool closeEnough(float a,float b) { return std::fabs(a-b) < 1.e-6f; }

int main()
{
    const float tracked[3]{ .1f, -.2f, .3f };
    CHECK(reach20::Unconstrained(tracked,tracked,false,false));
    CHECK(!reach20::Unconstrained(tracked,tracked,true,false));
    CHECK(!reach20::Unconstrained(tracked,tracked,false,true));
    for (int axis=0; axis<3; ++axis) {
        float moved[3]{tracked[0],tracked[1],tracked[2]};
        moved[axis] += 1.e-6f;
        CHECK(!reach20::Unconstrained(moved,tracked,false,false));
        moved[axis] = std::numeric_limits<float>::quiet_NaN();
        CHECK(!reach20::Unconstrained(moved,tracked,false,false));
    }

    // Disabling either setting cannot fall back to the other allowance.
    CHECK(reach20::FollowCap(.01f,0,6,1.f,false)==.01f);
    CHECK(reach20::FollowCap(.01f,6,0,1.f,true)==.01f);
    CHECK(reach20::FollowCap(.01f,6,6,0.f,false)==.01f);
    CHECK(reach20::FollowCap(.01f,6,6,std::numeric_limits<float>::quiet_NaN(),false)==.01f);
    CHECK(closeEnough(reach20::FollowCap(.01f,3,6,.5f,false),.02f));
    CHECK(closeEnough(reach20::FollowCap(.01f,3,6,0.f,true),.06f));
    CHECK(closeEnough(reach20::FollowCap(.01f,99,99,1.f,false),.06f));
    CHECK(closeEnough(reach20::FollowCap(.01f,99,99,0.f,true),.06f));
    CHECK(reach20::FollowCap(.08f,6,6,0.f,true)==.08f);

    // Sweep through both shoulders and the extension boundary. The same
    // amount of unassisted overreach and controller direction must survive
    // irrespective of whether manual follow ran before the contact tests.
    constexpr float length=.2813f+.2601f;
    for (int side=-1; side<=1; side+=2) {
        const float direction[3]{.6f*side,.8f,0.f};
        for (int cm=0; cm<=8; ++cm) {
            const float manual=.01f*cm;
            for (int pass=0; pass<2; ++pass) {
                const float cap=reach20::FollowCap(manual,2,3,pass ? 0.f : 1.f,pass!=0);
                const float limit=std::fmax(manual,pass ? .03f : .02f);
                for (int mm=-200; mm<=120; ++mm) {
                    const float excess=.001f*mm;
                    const float wrist[3]{direction[0]*(length+excess),direction[1]*(length+excess),0.f};
                    float shoulder[3]{}, delta[3]{};
                    const float prior=arm17::Slide(shoulder,wrist,length,manual,delta);
                    for (int i=0; i<3; ++i) { shoulder[i]+=delta[i]; }
                    const float extra=cap>manual ? arm17::Slide(shoulder,wrist,length,cap-prior,delta) : 0.f;
                    const float expected=std::fmin(limit,std::fmax(excess,0.f));
                    CHECK(closeEnough(prior+extra,expected));
                    for (int i=0; i<3; ++i) {
                        if (cap>manual) { shoulder[i]+=delta[i]; }
                        CHECK(closeEnough(shoulder[i],direction[i]*expected));
                        CHECK(closeEnough(wrist[i],direction[i]*(length+excess)));
                    }
                }
            }
        }
    }
    std::puts("Calibrated free hand and ledge reach checks passed");
}
