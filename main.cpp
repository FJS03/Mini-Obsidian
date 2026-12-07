#include <iostream>
#include <string>
#include "include/NoteStore.h"
#include "include/CLI.h"
#include "include/Server.h"

int main(int argc, char* argv[]) {
    if (!NoteStore::initDatabase("notes.db")) {
        std::cerr << "Failed to initialize database." << std::endl;
        return 1;
    }
    NoteStore::importNotesFromDisk();

    bool cliMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--cli") cliMode = true;
    }

    if (cliMode) {
        CLI::run();
    } else {
        Server::run(8080);
    }

    NoteStore::closeDatabase();
    return 0;
}