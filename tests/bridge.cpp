#include "../src/bridge/riff.h"
#include <cstdio>

#define VERIFY(x) if (!(x)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #x); return 1; }

int main() {
    int invalid[] = {0, 5, 0};
    int duplicate[] = {55, 2, 0, 55, 2, 10};
    int notes[] = {1000, 4, 0, 1000, 0, 0, 2000, 1, 0, 3000, 3, 0};
    VERIFY(!rs_create(nullptr, 2, 0, 1));
    VERIFY(!rs_create(invalid, 1, 2, 1));
    VERIFY(!rs_create(duplicate, 2, 2, 1));
    VERIFY(!rs_create(notes, 4, 5, 1));
    VERIFY(rs_step(nullptr, 1000, 0) == -1);
    rs_destroy(nullptr);
    auto p = rs_create(notes, 4, 4, 1);
    VERIFY(p && rs_step(p, 999, 1) == 1);
    VERIFY(rs_state(p, 0) == 0 && rs_state(p, 1) == 1);
    VERIFY(rs_step(p, 1000, 17) == 2 && rs_combo(p) == 2 && rs_score(p) == 200);
    VERIFY(rs_step(p, 999, 1) == -1 && rs_step(p, 1100, 32) == -1);
    VERIFY(rs_state(p, -1) == -1 && rs_state(p, 4) == -1);
    VERIFY(rs_step(p, 2100, 2) == 3 && rs_score(p) == 240);
    VERIFY(rs_step(p, 3300, 0) == 3 && rs_state(p, 3) == 2 && rs_combo(p) == 0);
    rs_destroy(p);
}
