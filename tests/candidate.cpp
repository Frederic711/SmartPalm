// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <smartpalm/opd2515.hpp>
#include <stdio.h>
#include <stdlib.h>

using namespace smartpalm;
using D = Decision;
using Q = Quality;

// Keep all checks enabled in Release builds.
#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); return false; \
} } while (false)

static Sample at(uint32_t t, uint16_t x, Palm palm = Palm::history()) {
    return {t, {x, 120}, palm, Q::tip, 1};
}

static bool voting() {
    const Palm still = Palm::tracked(4, {300,120});
    Candidate c(opd2515::config);
    CHECK(c.update(at(0, 100, still)) == D::hold);
    CHECK(c.update(at(8, 124, still)) == D::hold);
    CHECK(c.update(at(16, 148, still)) == D::start_motion);
    CHECK(c.update(at(280, 170, still)) == D::motion);
    CHECK(c.cancel() == D::reject);
    CHECK(c.update(at(300, 180)) == D::reject);
    c.reset();
    for (uint16_t i=0; i<8; ++i) {
        const Palm joined = Palm::tracked(4,{uint16_t(300+24*i),120});
        CHECK(c.update(at(8u*i, uint16_t(100+24*i), joined)) == D::hold);
    }
    c.reset();
    CHECK(c.update(at(0,100, still)) == D::hold);
    CHECK(c.update(at(8,120, still)) == D::hold);
    CHECK(c.update(at(16,140, Palm::tracked(4,{320,120}))) == D::hold); // equality
    CHECK(c.update(at(24,141, Palm::tracked(4,{320,120}))) == D::start_motion);
    return true;
}

static bool continuity() {
    Candidate c(opd2515::config);
    CHECK(c.update(at(0,100)) == D::hold);
    CHECK(c.update(at(8,150)) == D::hold);
    CHECK(c.update(at(8,151)) == D::hold);
    CHECK(c.update(at(16,170,Palm::unresolved())) == D::hold);
    const Palm a = Palm::tracked(1,{400,0}), b = Palm::tracked(2,{400,0});
    CHECK(c.update(at(24,180,a)) == D::hold);
    CHECK(c.update(at(32,205,a)) == D::hold);
    CHECK(c.update(at(40,230,b)) == D::hold);
    CHECK(c.update(at(48,255,b)) == D::hold);
    CHECK(c.update(at(56,280)) == D::hold);
    Sample weak = at(64,305); weak.quality=Q::uncertain;
    CHECK(c.update(weak) == D::hold);
    CHECK(c.update(at(72,330)) == D::hold);
    CHECK(c.update(at(80,355)) == D::hold);
    CHECK(c.update(at(88,380)) == D::start_motion);
    Sample changed = at(96,390); changed.surface=2;
    CHECK(c.update(changed) == D::reject);
    CHECK(c.update(at(104,400)) == D::reject);
    c.reset();
    CHECK(c.update(at(110,100)) == D::hold);
    changed.ms=118;
    CHECK(c.update(changed) == D::reject);
    return true;
}

static bool bounds() {
    Candidate c(opd2515::config);
    for (uint32_t i=0;i<=25;++i)
        CHECK(c.update(at(10*i,uint16_t(100+i%2*10)))==D::hold); // jitter, not path length
    CHECK(c.update(at(251,200))==D::reject);
    c.reset();
    CHECK(c.update(at(UINT32_MAX-15, 0))==D::hold);
    CHECK(c.update(at(UINT32_MAX-7, 20))==D::hold);
    CHECK(c.update(at(0,40))==D::start_motion);
    c.reset();
    CHECK(c.update(at(100,0))==D::hold);
    CHECK(c.update(at(99,40))==D::reject);
    c.reset();
    Sample blocked=at(0,0); blocked.quality=Q::blocked;
    CHECK(c.update(blocked)==D::reject);
    CHECK(c.update(at(8,100))==D::reject);
    c.reset();
    Sample invalid=at(0,0); invalid.surface=0;
    CHECK(c.update(invalid)==D::reject);
    Candidate bad({40,1,250});
    CHECK(bad.update(at(0,0))==D::reject);
    Candidate large({65535,2,250});
    CHECK(large.update({0,{0,0},Palm::tracked(17,{0,0}),Q::tip,7})==D::hold);
    CHECK(large.update({8,{65535,65535},Palm::tracked(17,{65535,65535}),Q::tip,7})==D::hold);
    CHECK(large.update({16,{65535,65535},Palm::tracked(17,{0,0}),Q::tip,7})==D::start_motion);
    return true;
}

static bool profile() {
    opd2515::Blob b{7,95,300,165,120,true,false,false};
    CHECK(opd2515::quality(b)==Q::tip);
    b.z_unstable=true;
    CHECK(opd2515::quality(b)==Q::uncertain);
    b.palm=true;
    CHECK(opd2515::quality(b)==Q::blocked);
    CHECK(!opd2515::remember_palm(true,true,false));
    CHECK(opd2515::remember_palm(true,true,true));
    CHECK(opd2515::remember_palm(true,false,false));
    return true;
}

static bool after_delivery() {
    using Origin = RoutedStroke::Origin;
    using Action = RoutedStroke::Action;
    // An ordinary contact can be stationary. No movement threshold to keep it.
    RoutedStroke tip(17, 1, Origin::ordinary);
    RoutedStroke recovered(18, 1, Origin::recovered);
    CHECK(tip.follow(17, 1) == Action::keep);
    CHECK(recovered.follow(18, 1) == Action::motion_only);
    // A reused slot with a different contact generation cannot inherit a press.
    CHECK(tip.follow(19, 1) == Action::cancel);
    CHECK(tip.follow(17, 1) == Action::silent);
    CHECK(recovered.follow(18, 1) == Action::motion_only);
    CHECK(recovered.follow(18, 2) == Action::cancel);
    CHECK(recovered.cancel() == Action::silent);

    RoutedStroke interrupted(20, 1, Origin::ordinary);
    CHECK(interrupted.cancel() == Action::cancel);
    CHECK(interrupted.follow(20, 1) == Action::silent);
    RoutedStroke invalid(21, 0, Origin::ordinary);
    CHECK(invalid.follow(21, 1) == Action::silent);
    return true;
}

int main() {
    return voting() && continuity() && bounds() && profile() && after_delivery()
        ? EXIT_SUCCESS : EXIT_FAILURE;
}
