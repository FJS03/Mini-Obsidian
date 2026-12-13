#pragma once
#include <string>
#include <functional>

class PreviewEngine {
public:
    // Optional renderer that turns a wiki-link title into an HTML anchor.
    // When empty/unresolved, the caller should render plain text.
    // alias is the display text (defaults to title).
    using LinkRenderer = std::function<std::string(const std::string& title,
                                                  const std::string& alias)>;

    // Converts raw Markdown text into full HTML. linkRenderer, if provided, is
    // called for every [[Title]] occurrence and returns the replacement HTML.
    static std::string markdownToHtml(const std::string& markdownText,
                                      LinkRenderer linkRenderer = {});

    // Generates a preview.html file and opens it in the default browser
    static bool openPreviewInBrowser(const std::string& noteTitle, const std::string& markdownText);
};