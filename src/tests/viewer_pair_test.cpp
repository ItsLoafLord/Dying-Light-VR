#include "viewer_pair.h"
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstdio>

int main()
{
    using namespace dlvr::viewer_motion;
    int a, b;
    Pair p;
    assert(p.Scene(0) && p.Scene(1) && !p.Ready());
    p.Composite(&a);
    p.Composite(&a);
    assert(p.Ready() && p.target == &a);
    p.Composite(&b);
    assert(!p.Ready());
    p = {};
    p.Composite(&a);
    assert(p.Scene(1) && !p.Ready());
    assert(!p.Scene(1) && !p.Ready());
    p = {};
    assert(!p.Scene(-1) && !p.Scene(2) && !p.Ready());
    p = {};
    assert(p.Scene(1));
    p.Composite(&a);
    assert(p.Scene(0) && p.Ready());
    assert(!p.Scene(0) && !p.Ready());
    // Scene identity alone cannot authorize a stale second-eye depth map.
    for (int first : {0,1}) {
        const int second = 1-first;
        p = {};
        p.Composite(&a);
        assert(p.Scene(first) && p.Copied(first,1452,1562));
        assert(!p.Complete(first,false) && !p.Complete(first,true));
        assert(p.Scene(second) && p.Complete(first,false));
        assert(!p.Complete(second,false) && !p.Complete(first,true));
        assert(p.Copied(second,1452,1562) && p.Complete(1,true));
        assert(!p.Complete(-1,true) && !p.Complete(2,true));
        assert(!p.Copied(second,1452,1562) && !p.Complete(1,true));
        p = {};
        assert(p.Scene(first) && p.Copied(first,1452,1562));
        assert(p.Scene(second) && !p.Copied(second,1452,1561));
        p.Composite(&a);
        assert(!p.Complete(first,false) && !p.Complete(1,true));
        p = {};
        assert(!p.Copied(first,1,1)); // no matching tonemap scene
        p = {};
        assert(p.Scene(first) && !p.Copied(first,0,1562));
        p = {};
        assert(p.Scene(first) && p.Copied(first,1452,1562));
        assert(p.Scene(second) && p.Copied(second,1452,1562));
        assert(!p.Complete(1,true));
        p.Composite(&a);
        p.Composite(&b);
        assert(!p.Complete(1,true));
    }
    History h;
    assert(!h.Advance(1.,1452,1562,1,true));
    assert(std::abs(h.Advance(1.01,1452,1562,1,true)-.01f)<1.e-6f);
    assert(!h.Advance(1.02,1452,1562,1,false));
    assert(!h.Advance(1.03,1452,1562,1,true));
    assert(!h.Advance(1.04,1452,1562,0,true));
    assert(!h.Advance(1.05,1440,1500,0,true));
    assert(!h.Advance(1.3,1440,1500,0,true));
    assert(!h.Advance(1.3,1440,1500,0,true));
    assert(!h.Advance(1.2,1440,1500,0,true));
    assert(!Exposure(0,.014f) && !Exposure(25,0) && !Exposure(50,.5f));
    for (int hz=30;hz<=144;hz+=6) {
        float dt=1.f/hz;
        assert(std::abs(Exposure(55,dt)*dt-.0099f) < .00001f);
    }
    std::puts("Viewer pairing, stale frames, size changes and exposure passed.");
}
