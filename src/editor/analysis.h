#pragma once
#include "ui.h"

// Publish a new song only after the worker exits successfully. Avoid partial
// tracks in the library and keep the original audio untouched.
namespace analysis {
fs::path python() {
    fs::path local = fs::absolute("IA/.venv/Scripts/python.exe");
    if (fs::is_regular_file(local)) return local;
    wstring path;
    wifstream in("IA/python.local");
    if (getline(in, path) && fs::is_regular_file(path) && fs::path(path).filename() == L"python.exe")
        return fs::path(path);
    return {};
}
bool available() { return !python().empty() && fs::is_regular_file("IA/import_song.py"); }

struct Worker {
    PROCESS_INFORMATION process{};
    ~Worker() {
        if (process.hThread) CloseHandle(process.hThread);
        if (process.hProcess) CloseHandle(process.hProcess);
    }
};
fs::path import(const fs::path &input) {
    fs::path destination = fs::path("Musicas") / input.stem();
    for (int n = 2; fs::exists(destination); n++)
        destination = fs::path("Musicas") / (input.stem().wstring() + L" (" + to_wstring(n) + L")");
    const auto tmp = fs::absolute("IA") / (L"job-" + to_wstring(GetCurrentProcessId()) + L"-" +
                                           to_wstring(ticks()));
    check(fs::create_directory(tmp), "Falha ao iniciar a análise.");
    auto quote = [](fs::path p) { return L"\"" + fs::absolute(p).wstring() + L"\""; };
    const auto exe = python();
    auto cmd = quote(exe) + L" -B -s " + quote("IA/import_song.py") + L" " + quote(input) + L" " + quote(tmp);
    STARTUPINFOW start{sizeof(start)};
    Worker worker;
    check(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                         nullptr,nullptr,&start,&worker.process), "Não consegui iniciar o Python da IA.");
    Uint64 began = ticks();
    bool canceled = false;
    while (WaitForSingleObject(worker.process.hProcess, 50) == WAIT_TIMEOUT) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
                canceled = true;
                if (event.type == SDL_QUIT) quit = true;
            }
            if (event.type == SDL_DROPFILE) SDL_free(event.drop.file);
        }
        if (canceled) {
            TerminateProcess(worker.process.hProcess, 1);
            WaitForSingleObject(worker.process.hProcess, 5000);
            break;
        }
        blit(menuArt);
        box(0, 0, 1600, 900, alpha(black, 213));
        tape(385, 321, 830, 83);
        txt("ANÁLISE DE GUITARRA", 800, 362, 52, black, true);
        small(utf(input.stem().wstring()), 800, 449, 27, white, true, 1080);
        small("Separação local e cinco mapas    /    " + to_string((ticks()-began)/1000) +
              " s    /    Esc para cancelar",800,519,22,cyan,true);
        present();
    }
    DWORD code = 1;
    GetExitCodeProcess(worker.process.hProcess, &code);
    if (canceled || code != 0 || !fs::is_regular_file(tmp / "faixa.json")) {
        error_code ec;
        if (fs::exists(tmp / "erro.log"))
            fs::copy_file(tmp / "erro.log","IA/ultimo-erro.log",fs::copy_options::overwrite_existing,ec);
        // Only the private job directory created for this process.
        if (code != STILL_ACTIVE && tmp.parent_path() == fs::absolute("IA")) fs::remove_all(tmp,ec);
        throw runtime_error(canceled ? "Importação cancelada." :
            "A IA falhou. Confira IA/ultimo-erro.log ou use Shift + Importar para o modo rápido.");
    }
    fs::rename(tmp, destination);
    return destination;
}
}
