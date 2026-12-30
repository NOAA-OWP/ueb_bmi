// Round-trip test for UEB BMI state serialization.
#include "bmi_ueb.hxx"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

static std::vector<char> grab(ueb::BmiUEB& m) {
    int dummy = 0;
    m.SetValue("serialization_create", &dummy);
    uint64_t len = 0;
    m.GetValue("serialization_size", &len);
    std::vector<char> blob(len);
    m.GetValue("serialization_state", blob.data());
    return blob;
}

static uint64_t fnv(const std::vector<char>& v) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : v) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

int main(int argc, char** argv) {
    const char* cfg = argc > 1 ? argv[1] : "data/ueb/control.dat";
    int fails = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
        if (!ok) ++fails;
    };

    ueb::BmiUEB a; a.Initialize(cfg);
    for (int i = 0; i < 100; ++i) a.Update();
    auto snap = grab(a);

    uint64_t hdr; std::memcpy(&hdr, snap.data(), 8);
    check(snap.size() > 8 && hdr == snap.size() - 8, "header holds payload size");
    std::printf("INFO: blob %zu bytes, fnv1a=%016llx\n", snap.size(), (unsigned long long)fnv(snap));

    auto snap2 = grab(a);
    check(snap == snap2, "re-serializing without stepping is byte-identical");

    int dummy = 0;
    a.SetValue("serialization_free", &dummy);
    uint64_t len_after_free = 99; a.GetValue("serialization_size", &len_after_free);
    check(len_after_free == 0, "serialization_free resets size to 0");

    for (int i = 0; i < 200; ++i) a.Update();
    auto endA = grab(a);

    ueb::BmiUEB b; b.Initialize(cfg);
    b.SetValue("serialization_state", snap.data());
    std::printf("INFO: restored model time=%g s\n", b.GetCurrentTime());
    for (int i = 0; i < 200; ++i) b.Update();
    auto endB = grab(b);
    check(endA == endB, "restored model evolves identically to original");

    a.Finalize(); b.Finalize();
    std::printf("%s\n", fails ? "SOME TESTS FAILED" : "ALL PASSED");
    return fails ? 1 : 0;
}
