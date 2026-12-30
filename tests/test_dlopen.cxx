// Checks that libbmiuebcxx exports the two extern "C" entry points ngen looks
// up: dlopen the library the way ngen does (RTLD_NOW | RTLD_LOCAL, so any
// unresolved symbol fails here too), then dlsym bmi_model_create and
// bmi_model_destroy. The model itself is not run.
//
// This build uses default visibility, so it does not test the visibility
// override in src/CMakeLists.txt that ngen's hidden-by-default build needs;
// ngen's ExternLibLoad.bmiuebcxx test checks that inside a real ngen build.
//
// Usage: test_dlopen <path/to/libbmiuebcxx>
#include <dlfcn.h>
#include <cstdio>
#include <initializer_list>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: %s <library>\n", argv[0]);
        return 2;
    }

    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        std::fprintf(stderr, "FAIL: dlopen: %s\n", dlerror());
        return 1;
    }

    int rc = 0;
    for (const char* name : {"bmi_model_create", "bmi_model_destroy"}) {
        if (!dlsym(lib, name)) {
            std::fprintf(stderr, "FAIL: %s not exported\n", name);
            rc = 1;
        }
    }
    dlclose(lib);

    if (rc == 0) std::printf("PASS: bmi_model_create and bmi_model_destroy are exported\n");
    return rc;
}
