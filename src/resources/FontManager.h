#pragma once

#include "raylib.h"

#include <string>
#include <vector>

namespace brick {

class FontManager {
public:
    bool load();
    void unload();

    Font get() const;

private:
    static std::vector<int> decodeUtf8Codepoints(const std::string& text);
    static std::vector<int> buildFontCodepoints();

    Font font_ {};
    std::vector<int> codepoints_;
};

} // namespace brick
