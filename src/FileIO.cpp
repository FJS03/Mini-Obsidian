#include "../include/FileIO.h"
#include <fstream>
#include <sstream>
#include <cstdio>
#include <filesystem>

// Creates any missing folders in a "folder/name.md" style path.
static void ensureParentDirs(const std::string& fullPath) {
    std::filesystem::path p(fullPath);
    std::error_code ec;
    if (p.has_parent_path() && !p.parent_path().empty()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
}

bool FileIO::saveNote(const std::string& filename, const std::string& content) {
    std::string fullPath = "notes/" + filename;
    ensureParentDirs(fullPath);
    std::ofstream outFile(fullPath);
    if (!outFile.is_open()) {
        return false;
    }
    outFile << content;
    outFile.close();
    return true;
}

std::string FileIO::readNote(const std::string& filename) {
    std::string fullPath = "notes/" + filename;
    std::ifstream inFile(fullPath);
    if (!inFile.is_open()) {
        return "";
    }
    std::stringstream buffer;
    buffer << inFile.rdbuf();
    return buffer.str();
}

bool FileIO::deleteNote(const std::string& filename) {
    std::string fullPath = "notes/" + filename;
    return (std::remove(fullPath.c_str()) == 0);
}