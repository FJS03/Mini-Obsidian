#pragma once
#include <string>

class DocxExport {
public:
    // Exports a note to a .docx file (manual ZIP + OOXML). Returns true on success.
    static bool exportNoteToDocx(const std::string& noteTitle,
                                 const std::string& markdownText,
                                 const std::string& outputDocxPath);
};
