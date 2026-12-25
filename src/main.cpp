#include "Pipeline.h"
#ifdef PLATE_QT
int workbench(int argc,wchar_t** argv);
#else
#include "UI.h"
#endif
#include <chrono>
#include <fstream>

namespace fs = std::filesystem;

// Input is a UTF-8 file list. No annotation is passed into the recognizer.
int batch(const fs::path& list, const fs::path& output, bool fixed) {
    ifstream input(list);
    ofstream out(output);
    if (!input || !out) return 2;
    Pipeline pipeline;
    if (!pipeline.load()) return 3;
    string path;
    while (getline(input,path)) {
        auto start = chrono::steady_clock::now();
        auto r = pipeline.run(fs::u8path(path), fixed);
        auto ms = chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
        out << r.status << '\t' << r.box.x << '\t' << r.box.y << '\t'
            << r.box.width << '\t' << r.box.height << '\t' << ms << '\t';
        for (auto& token : r.results) out << fs::path(token).u8string();
        out << '\t';
        for (auto score : r.scores) out << score << ' ';
        out << '\n';
    }
    return out ? 0 : 4;
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 5 && wstring(argv[1]) == L"--batch") {
        wstring mode = argv[4];
        if (mode != L"fixed" && mode != L"adaptive") return 2;
        return batch(argv[2],argv[3],mode == L"fixed");
    }
#ifdef PLATE_QT
    return workbench(argc,argv);
#else
    if (argc != 1) return 2;
    Application app;
    return app.run(GetModuleHandle(nullptr));
#endif
}
