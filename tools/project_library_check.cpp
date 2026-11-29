// Project library: create, name, save, switch, rename and delete projects.

#include "mich/engine.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

namespace fs = std::filesystem;

namespace {

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

int findName(const mich::Engine& e, const std::string& name) {
    for (int i = 0; i < e.projectCount(); ++i)
        if (e.projectNameAt(i) == name) return i;
    return -1;
}

}  // namespace

int main() {
    const fs::path dir = "/tmp/mich_project_library";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        e->setProjectDirectory(dir.string());
        std::string error;
        if (!e->openLastProject(error)) return fail(error.c_str());
        if (e->projectCount() != 1 || e->projectName() != "PROJECT 01")
            return fail("blank library did not create PROJECT 01");

        e->setTempo(101.0f);
        e->setParam(0, mich::pid::Cut, 0.31f);
        if (!e->newProjectNamed("BASS LINE", error))
            return fail(error.c_str());
        if (e->projectCount() != 2) return fail("new project count");
        if (e->projectName() != "BASS LINE") return fail("new project name");
        e->setTempo(133.0f);
        e->setParam(0, mich::pid::Cut, 0.77f);
        if (!e->saveProjectCurrent(error)) return fail(error.c_str());

        const int bass = findName(*e, "BASS LINE");
        if (bass < 0) return fail("BASS LINE missing from browser");
        if (!e->newProjectNamed("DRUM JAM", error))
            return fail(error.c_str());
        if (e->projectCount() != 3) return fail("third project count");

        if (!e->loadProjectAt(bass, error)) return fail(error.c_str());
        float frame[2] = {};
        e->render(frame, 1, 2);  // apply the queued pattern
        if (e->projectName() != "BASS LINE") return fail("load by browser");
        if (std::abs(e->tempo() - 133.0f) > 0.1f)
            return fail("switched project tempo");
        if (std::abs(e->param(0, mich::pid::Cut) - 0.77f) > 0.01f)
            return fail("switched project parameter");

        if (!e->renameProject("BASS 2", error)) return fail(error.c_str());
        if (e->projectName() != "BASS 2") return fail("rename");
        if (!e->saveProjectCurrent(error)) return fail(error.c_str());

        if (!e->deleteCurrentProject(error)) return fail(error.c_str());
        if (e->projectCount() != 2) return fail("delete count");
        if (e->projectName() == "BASS 2") return fail("deleted active project");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        e->setProjectDirectory(dir.string());
        std::string error;
        if (!e->openLastProject(error)) return fail(error.c_str());
        if (e->projectCount() != 2) return fail("reopened project count");
        if (e->projectName().empty()) return fail("reopened project name");
        std::printf("reopened: %s (%d projects)\n",
                    e->projectName().c_str(), e->projectCount());
    }

    fs::remove_all(dir, ec);
    std::printf("OK: project library create/save/switch/rename/delete\n");
    return 0;
}
