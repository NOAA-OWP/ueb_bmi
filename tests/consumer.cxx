// Built by install_consumer.cmake against an installed ueb-bmi, using only
// the flags `pkg-config --cflags --libs uebcxx` gives (plus the dependencies'
// include paths, which uebcxx.pc does not declare). Checks that the installed
// headers are complete and that the library links and runs.
//
// Usage: consumer <control_file>
#include "bmi_ueb.hxx"
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: %s <control_file>\n", argv[0]);
        return 2;
    }
    ueb::BmiUEB* model = bmi_model_create();
    model->Initialize(argv[1]);
    model->Update();
    std::printf("PASS: %s, t=%g %s\n", model->GetComponentName().c_str(),
                model->GetCurrentTime(), model->GetTimeUnits().c_str());
    model->Finalize();
    bmi_model_destroy(model);
    return 0;
}
