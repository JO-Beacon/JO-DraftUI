#include "jo_draftui/skia_text.hpp"

#ifdef JO_DRAFTUI_HAS_SKIA

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkFontStyle.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRect.h"
#include "include/core/SkString.h"
#include "include/core/SkTypeface.h"
#include "include/ports/SkFontMgr_empty.h"

#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/ParagraphStyle.h"
#include "modules/skparagraph/include/TextStyle.h"
#include "modules/skparagraph/include/TypefaceFontProvider.h"
#include "modules/skunicode/include/SkUnicode.h"
#include "modules/skunicode/include/SkUnicode_icu.h"

#include <windows.h>

namespace jo::draftui::skia {

namespace tl = ::skia::textlayout;
namespace {

constexpr float kUnboundedWidth = 100000.0f;

/// 家族别名：注册字体时用这个名字，段落排版也用它，不再依赖字体文件里的真实家族名。
const char* alias_for(FontFamily family) {
    switch (family) {
        case FontFamily::sans:
            return "sans";
        case FontFamily::serif:
            return "serif";
        case FontFamily::mono:
            return "mono";
        case FontFamily::icon:
            return "icon";
    }
    return "sans";
}

SkColor4f to_sk(Color color) {
    return SkColor4f{color.r, color.g, color.b, color.a};
}

SkRect to_sk(const Rect& rect) {
    return SkRect::MakeLTRB(rect.left, rect.top, rect.right, rect.bottom);
}

std::string to_utf8(std::wstring_view text) {
    if (text.empty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                           static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (length <= 0) return {};
    std::string out(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        out.data(), length, nullptr, nullptr);
    return out;
}

tl::TextAlign to_sk_align(TextAlign align) {
    switch (align) {
        case TextAlign::leading:
            return tl::TextAlign::kLeft;
        case TextAlign::center:
            return tl::TextAlign::kCenter;
        case TextAlign::trailing:
            return tl::TextAlign::kRight;
    }
    return tl::TextAlign::kLeft;
}

SkFontStyle to_sk_weight(FontWeight weight) {
    switch (weight) {
        case FontWeight::normal:
            return SkFontStyle(SkFontStyle::kNormal_Weight, SkFontStyle::kNormal_Width,
                               SkFontStyle::kUpright_Slant);
        case FontWeight::semi_bold:
            return SkFontStyle(SkFontStyle::kSemiBold_Weight,
                               SkFontStyle::kNormal_Width,
                               SkFontStyle::kUpright_Slant);
        case FontWeight::bold:
            return SkFontStyle(SkFontStyle::kBold_Weight, SkFontStyle::kNormal_Width,
                               SkFontStyle::kUpright_Slant);
    }
    return SkFontStyle();
}

}  // namespace

struct TextLayout::Impl {
    sk_sp<SkFontMgr> font_mgr;
    sk_sp<tl::FontCollection> collection;
    sk_sp<tl::TypefaceFontProvider> provider;
    sk_sp<SkUnicode> unicode;
    std::map<int, sk_sp<SkTypeface>> faces;

    bool has_family(FontFamily family) const {
        return faces.find(static_cast<int>(family)) != faces.end();
    }

    std::unique_ptr<tl::Paragraph> build(
        std::wstring_view text, const TextStyle& style, float layout_width,
        bool wrap) {
        if (!collection || !unicode || text.empty()) return nullptr;

        // 没注册的家族回退到 sans，避免整段文字直接消失。
        const FontFamily family = has_family(style.family)
                                      ? style.family
                                      : FontFamily::sans;
        if (!has_family(family)) return nullptr;

        tl::ParagraphStyle paragraph_style;
        paragraph_style.setTextAlign(to_sk_align(style.align));
        if (!wrap) paragraph_style.setMaxLines(1);

        tl::TextStyle text_style;
        SkPaint text_paint;
        text_paint.setColor4f(to_sk(style.color));
        text_style.setForegroundPaint(text_paint);
        text_style.setFontSize(style.size);
        text_style.setFontStyle(to_sk_weight(style.weight));
        text_style.setFontFamilies({SkString(alias_for(family))});
        if (style.line_height > 0.0f) {
            text_style.setHeight(style.line_height);
            text_style.setHeightOverride(true);
        }

        auto builder = tl::ParagraphBuilder::make(
            paragraph_style, collection, unicode);
        if (!builder) return nullptr;
        builder->pushStyle(text_style);
        const std::string utf8 = to_utf8(text);
        builder->addText(utf8.c_str());
        builder->pop();

        std::unique_ptr<tl::Paragraph> paragraph = builder->Build();
        if (!paragraph) return nullptr;
        paragraph->layout(layout_width);
        return paragraph;
    }
};

TextLayout::TextLayout() : impl_(std::make_unique<Impl>()) {
    impl_->font_mgr = SkFontMgr_New_Custom_Empty();
    impl_->provider = sk_make_sp<tl::TypefaceFontProvider>();
    impl_->collection = sk_make_sp<tl::FontCollection>();
    impl_->collection->setDefaultFontManager(impl_->provider);
    impl_->unicode = SkUnicodes::ICU::Make();
}

TextLayout::~TextLayout() = default;

bool TextLayout::valid() const {
    return impl_ != nullptr && impl_->collection != nullptr &&
           impl_->unicode != nullptr;
}

bool TextLayout::add_font_file(const std::filesystem::path& path,
                               FontFamily family) {
    if (!impl_->font_mgr || !impl_->provider) return false;
    auto typeface = impl_->font_mgr->makeFromFile(path.string().c_str());
    if (!typeface) return false;
    impl_->faces[static_cast<int>(family)] = typeface;
    impl_->provider->registerTypeface(typeface, SkString(alias_for(family)));
    return true;
}

float TextLayout::measure(std::wstring_view text, const TextStyle& style) {
    if (!valid()) return 0.0f;
    TextStyle measured = style;
    measured.align = TextAlign::leading;
    auto paragraph = impl_->build(text, measured, kUnboundedWidth, false);
    return paragraph ? paragraph->getLongestLine() : 0.0f;
}

void TextLayout::draw(SkCanvas* canvas, const Rect& rect,
                      std::wstring_view text, const TextStyle& style) {
    if (canvas == nullptr || !valid()) return;
    // 对齐（居中/右对齐）是相对排版宽度算的，所以非换行模式也按矩形宽度排版；
    // 否则居中文本会被排到 100000px 宽的行里，整段跑出屏幕。
    const float layout_width = std::max(1.0f, rect.width());
    auto paragraph = impl_->build(text, style, layout_width, style.wrap);
    if (!paragraph) return;

    float x = rect.left;
    float y = rect.top;
    if (style.center_vertical) {
        y = rect.top + (rect.height() - paragraph->getHeight()) * 0.5f;
    }

    if (style.wrap) {
        canvas->save();
        canvas->clipRect(to_sk(rect), true);
        paragraph->paint(canvas, x, y);
        canvas->restore();
    } else {
        paragraph->paint(canvas, x, y);
    }
}

}  // namespace jo::draftui::skia

#endif  // JO_DRAFTUI_HAS_SKIA
