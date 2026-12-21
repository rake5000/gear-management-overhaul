#include "core/gui.h"

#include <algorithm>
#include <cstring>

#include "core/game.h"

namespace gui {

namespace {

constexpr int32_t kSizeY = sizeof(int); // GUI::Item::m_size is int[2] {x, y}

void FindAllInto(void* parent, const char* name, int depth, std::vector<void*>& out)
{
    if (depth > kMaxDepth)
        return;
    for (void* c : Children(parent)) {
        if (strcmp(Name(c), name) == 0)
            out.push_back(c);
        FindAllInto(c, name, depth + 1, out);
    }
}

} // namespace

void* Find(void* parent, const char* name)
{
    return parent ? dk2ml::gui::Find(game::api, name, parent) : nullptr; // (the kit takes NULL as the whole GUI)
}

std::vector<void*> FindAll(void* parent, const char* name)
{
    std::vector<void*> out;
    if (parent && name)
        FindAllInto(parent, name, 0, out);
    return out;
}

int SizeX(const void* item)
{
    return item ? dk2ml::At<int>(item, game::GUI_Item_m_size.Offset()) : 0;
}

int SizeY(const void* item)
{
    return item ? dk2ml::At<int>(item, game::GUI_Item_m_size.Offset() + kSizeY) : 0;
}

void SetSize(void* item, int w, int h)
{
    if (!item)
        return;
    if (w >= 0)
        dk2ml::At<int>(item, game::GUI_Item_m_size.Offset()) = w;
    if (h >= 0)
        dk2ml::At<int>(item, game::GUI_Item_m_size.Offset() + kSizeY) = h;
}

bool IsA(const void* item, const void* vtbl)
{
    return item && *static_cast<const void* const*>(item) == vtbl;
}

bool IsHidden(const void* item)
{
    return !dk2ml::gui::IsShown(game::api, const_cast<void*>(item));
}

void* Parent(const void* item)
{
    return dk2ml::gui::Parent(game::api, const_cast<void*>(item));
}

std::vector<void*> Children(const void* item)
{
    void* self = const_cast<void*>(item);
    std::vector<void*> children(64);
    int n = dk2ml::gui::Children(game::api, self, children.data(), static_cast<int>(children.size()));
    if (n > static_cast<int>(children.size())) { // more than we guessed: ask again with room for all
        children.resize(n);
        n = dk2ml::gui::Children(game::api, self, children.data(), n);
    }
    children.resize(std::min<size_t>(static_cast<size_t>(n), children.size()));
    return children;
}

const char* Name(const void* item)
{
    return dk2ml::gui::Name(game::api, const_cast<void*>(item));
}

const char* Text(const void* item)
{
    return IsA(item, game::GUI_StaticText_vftable.Address())
               ? dk2ml::At<const char*>(item, game::GUI_StaticText_m_text.Offset())
               : nullptr;
}

void ShowIf(void* item, bool show)
{
    if (item)
        dk2ml::gui::Show(game::api, item, show);
}

void SetTextColor(void* item, unsigned color)
{
    if (IsA(item, game::GUI_StaticText_vftable.Address()))
        dk2ml::At<unsigned>(item, game::GUI_StaticText_m_textRenderObject.Offset() +
                                      game::GUI_sTextRenderObject_color.Offset()) = color;
}

unsigned TextColor(const void* item)
{
    return IsA(item, game::GUI_StaticText_vftable.Address())
               ? dk2ml::At<unsigned>(item, game::GUI_StaticText_m_textRenderObject.Offset() +
                                               game::GUI_sTextRenderObject_color.Offset())
               : 0;
}

namespace {

int TextHeight(void* label, const char* text)
{
    game::GUI_StaticText_ChangeText(label, text);
    return SizeY(label); // no sizeY: ChangeText stored the wrapped height
}

int TextWidth(void* label, const char* text)
{
    game::GUI_StaticText_ChangeText(label, text);
    return SizeX(label); // no sizeX: the laid-out width
}

// Sets text, or failing `fits`, the longest "..."-ended start of it that fits: whole words dropped from the end, or
// when even the first word alone doesn't fit, characters cut from it. `fits` sets the label's text and measures it,
// so the text left on the label is the last one tried; the result is set again at the end. Longer starts never fit
// better, so it's a binary search: a handful of layouts whatever the text's length.
template <typename Fits> void Truncate(const std::string& text, Fits fits)
{
    if (fits(text))
        return;
    std::vector<size_t> cuts; // candidate lengths, shortest first: into the first word, then whole words
    size_t firstWord = text.find(' ');
    if (firstWord == std::string::npos)
        firstWord = text.size();
    for (size_t len = 1; len < firstWord; len++)
        cuts.push_back(len);
    for (size_t i = 1; i < text.size(); i++)
        if (text[i] == ' ' && text[i - 1] != ' ')
            cuts.push_back(i);
    if (cuts.empty())
        return;
    auto candidate = [&](size_t k) { return text.substr(0, cuts[k]) + "..."; };
    size_t lo = 0, hi = cuts.size(); // the answer is the last k in [lo, hi) that fits; lo when none does
    while (hi - lo > 1) {
        size_t mid = lo + (hi - lo) / 2;
        if (fits(candidate(mid)))
            lo = mid;
        else
            hi = mid;
    }
    fits(candidate(lo));
}

} // namespace

float SetTextMeasured(void* text, const std::string& s)
{
    return IsA(text, game::GUI_StaticText_vftable.Address()) ? static_cast<float>(TextHeight(text, s.c_str())) : 0;
}

void StretchTo(void* image, float w, float h)
{
    if (!IsA(image, game::GUI_StaticImage_vftable.Address()))
        return;
    char* render = &dk2ml::At<char>(image, game::GUI_StaticImage_m_renderObject.Offset());
    const float* size = &dk2ml::At<float>(render, game::RenderObject2D_size.Offset());
    float* scale = &dk2ml::At<float>(render, game::RenderObject2D_scale.Offset());
    if (w > 0 && size[0] > 0)
        scale[0] = w / size[0];
    if (h > 0 && size[1] > 0)
        scale[1] = h / size[1];
    dk2ml::At<bool>(render, game::RenderObject2D_bNeedsUpdate.Offset()) = true;
}

void SetTextFitted(void* label, const std::string& text, TextFit& fit, int lines)
{
    if (!IsA(label, game::GUI_StaticText_vftable.Address()))
        return;
    if (fit.oneLine == 0) {
        fit.oneLine = TextHeight(label, "X");
        fit.twoLines = TextHeight(label, "X\nX");
        if (fit.oneLine <= 0 || fit.twoLines <= fit.oneLine)
            fit.oneLine = -1; // can't measure: texts are set as they are
    }
    if (fit.oneLine < 0) {
        game::GUI_StaticText_ChangeText(label, text.c_str());
        return;
    }
    int line = fit.twoLines - fit.oneLine;
    int limit = (lines <= 1 ? fit.oneLine : fit.twoLines) + line / 2; // halfway to the next line
    Truncate(text, [&](const std::string& s) { return TextHeight(label, s.c_str()) <= limit; });
}

void SetTextFittedWidth(void* label, const std::string& text, float maxW)
{
    if (!IsA(label, game::GUI_StaticText_vftable.Address()))
        return;
    Truncate(text, [&](const std::string& s) { return TextWidth(label, s.c_str()) <= maxW; });
}

void FitImage(void* image, float boxW, float boxH, float maxScale)
{
    if (!IsA(image, game::GUI_StaticImage_vftable.Address()) || maxScale <= 0 || boxW <= 0 || boxH <= 0)
        return;
    // SetImageAndImplicitSize wrote the texture's pixel size into the inline RenderObject2D and kept its scale
    char* render = &dk2ml::At<char>(image, game::GUI_StaticImage_m_renderObject.Offset());
    const float* size = &dk2ml::At<float>(render, game::RenderObject2D_size.Offset());
    if (size[0] <= 0 || size[1] <= 0)
        return;
    float s = maxScale;
    if (boxW / size[0] < s)
        s = boxW / size[0];
    if (boxH / size[1] < s)
        s = boxH / size[1];
    float* scale = &dk2ml::At<float>(render, game::RenderObject2D_scale.Offset());
    if (scale[0] == s && scale[1] == s)
        return;
    scale[0] = scale[1] = s;
    dk2ml::At<bool>(render, game::RenderObject2D_bNeedsUpdate.Offset()) = true;
}

void AddChild(void* parent, void* item)
{
    dk2ml::gui::AddChild(game::api, parent, item);
}

void InsertBefore(void* parent, void* anchor, const std::vector<void*>& items)
{
    if (!parent)
        return;
    std::vector<void*> children = Children(parent);
    auto at = std::find(children.begin(), children.end(), anchor);
    for (void* item : items)
        if (item)
            AddChild(parent, item);
    for (; at != children.end(); ++at)
        if (std::find(items.begin(), items.end(), *at) == items.end())
            AddChild(parent, *at);
}

void* CloneStaticImage(void* tmpl, void* parent, const char* name)
{
    if (!IsA(tmpl, game::GUI_StaticImage_vftable.Address()) || !game::GUI_StaticImage_CloneInternal.Resolved())
        return nullptr;
    void* clone = game::GUI_StaticImage_CloneInternal(tmpl);
    if (!clone)
        return nullptr;
    // what the game does for its own cloned list items: re-resolve action targets
    game::GUI_Item_UpdatePointerReferences(clone, clone, game::GuiRoot());
    game::GUI_Item_SetName(clone, name);
    if (parent)
        AddChild(parent, clone);
    return clone;
}

void SetOrigin(void* item, float x, float y)
{
    dk2ml::gui::SetOrigin(game::api, item, x, y);
}

void ShiftBy(void* item, float dy)
{
    dk2ml::At<float>(item, game::GUI_Item_m_alignOffset.Offset() + static_cast<int32_t>(sizeof(float))) += dy;
    dk2ml::At<float>(item, game::GUI_Item_m_localOrigin.Offset() + static_cast<int32_t>(sizeof(float))) += dy;
}

float OffsetY(void* item)
{
    return dk2ml::At<float>(item, game::GUI_Item_m_alignOffset.Offset() + static_cast<int32_t>(sizeof(float)));
}

void SetCallback(void* item, int64_t event, Callback fn)
{
    dk2ml::gui::OnAction(game::api, item, event, fn);
}

} // namespace gui
