#include "FontManager.h"

#include <set>

namespace brick {

std::vector<int> FontManager::decodeUtf8Codepoints(const std::string& text) {
    std::vector<int> codepoints;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        int codepoint = 0;
        std::size_t length = 1;
        if ((first & 0x80) == 0) {
            codepoint = first;
        } else if ((first & 0xE0) == 0xC0 && i + 1 < text.size()) {
            codepoint = ((first & 0x1F) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3F);
            length = 2;
        } else if ((first & 0xF0) == 0xE0 && i + 2 < text.size()) {
            codepoint = ((first & 0x0F) << 12)
                | ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 6)
                | (static_cast<unsigned char>(text[i + 2]) & 0x3F);
            length = 3;
        } else if ((first & 0xF8) == 0xF0 && i + 3 < text.size()) {
            codepoint = ((first & 0x07) << 18)
                | ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 12)
                | ((static_cast<unsigned char>(text[i + 2]) & 0x3F) << 6)
                | (static_cast<unsigned char>(text[i + 3]) & 0x3F);
            length = 4;
        } else {
            codepoint = '?';
        }
        codepoints.push_back(codepoint);
        i += length;
    }
    return codepoints;
}

std::vector<int> FontManager::buildFontCodepoints() {
    // 基本 ASCII 可打印字符
    std::set<int> unique;
    for (int codepoint = 32; codepoint <= 126; ++codepoint) {
        unique.insert(codepoint);
    }

    // UI 中常用的中文/符号字符（保证菜单和提示显示）
    const std::string uiText =
        "胡闹砖块请选择难度简单中等困难按选择回车默认退出返回玩家指引下方挡板上方控制下一步主菜单"
        "说明普通一击破坏分变向击碎后小球随机改变方向但大方向向下三击需要击中才得分剩余计分掉球"
        "：，。！（）←→/ 1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    for (int codepoint : decodeUtf8Codepoints(uiText)) {
        unique.insert(codepoint);
    }

    // 常用中文区间：CJK Unified Ideographs、CJK Extension A、CJK 标点等
    for (int cp = 0x4E00; cp <= 0x9FFF; ++cp) unique.insert(cp); // 基本汉字
    for (int cp = 0x3400; cp <= 0x4DBF; ++cp) unique.insert(cp); // 扩展A
    for (int cp = 0x3000; cp <= 0x303F; ++cp) unique.insert(cp); // 符号与标点
    for (int cp = 0xFF00; cp <= 0xFFEF; ++cp) unique.insert(cp); // 全角字符区

    return {unique.begin(), unique.end()};
}

bool FontManager::load() {
    const char* fontPath = "assets/fonts/NotoSansCJKsc-Regular.ttf";
    if (!FileExists(fontPath)) {
        TraceLog(LOG_ERROR, "Missing Chinese font: assets/fonts/NotoSansCJKsc-Regular.ttf");
        return false;
    }

    codepoints_ = buildFontCodepoints();
    font_ = LoadFontEx(fontPath, 48, codepoints_.data(), static_cast<int>(codepoints_.size()));
    if (font_.texture.id == 0 || font_.glyphCount == 0) {
        TraceLog(LOG_ERROR, "Failed to load Chinese font: assets/fonts/NotoSansCJKsc-Regular.ttf");
        return false;
    }
    SetTextureFilter(font_.texture, TEXTURE_FILTER_BILINEAR);
    return true;
}

void FontManager::unload() {
    if (font_.texture.id != 0) {
        UnloadFont(font_);
        font_ = {};
    }
}

Font FontManager::get() const {
    return font_;
}

} // namespace brick
