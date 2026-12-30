#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcOptionsDialogExtInterfaceName = "GoldSrcClientExt_OptionsDialog_004";

// Opaque handle identifying an item of an IGoldSrcOptionsPage, for that page only and as long as it. Zero represents
// none.
using OptionsItemHandle = std::uint64_t;

inline constexpr OptionsItemHandle kInvalidOptionsItemHandle = 0;

// The largest OptionsItemDesc::rowWide and rowTall.
inline constexpr std::uint32_t kMaxOptionsRowSize = 1024;

// The most choices a combo box has.
inline constexpr std::uint32_t kMaxOptionsChoices = 256;

// The most steps between a slider's minimum and maximum.
inline constexpr std::uint32_t kMaxOptionsSliderSteps = 10000;

// The most characters a text entry holds, in wchar_t units, and the bytes of UTF-8 any such text fits in, terminator
// included.
inline constexpr std::uint32_t kMaxOptionsTextChars = 255;
inline constexpr std::uint32_t kMaxOptionsTextBytes = kMaxOptionsTextChars * 4 + 1;

// What every item of a page has. Texts are a "#Token" of VGUI2's localization, or UTF-8 text; a plugin adds strings of
// its own to VGUI2's localization (ILocalize::AddString). Strings and arrays of the item descriptions are borrowed for
// the duration of the call that adds the item.
struct OptionsItemDesc
{
    // Not null.
    const char* label = nullptr;

    // Shown while the cursor rests on the item; null or empty shows none.
    const char* tooltip = nullptr;

    // The size of the item's row in the units of VGUI2's proportional layouts (.res files), at most kMaxOptionsRowSize.
    // Zero takes the width of the list, which also limits any other width, and GameUI's default height.
    std::uint32_t rowWide = 0;
    std::uint32_t rowTall = 0;
};

// A check box, with a status beside it.
struct OptionsCheckItemDesc
{
    OptionsItemDesc item;

    // Null shows none.
    const char* status = nullptr;

    bool checked = false;
};

// A label and a combo box, which offers `choices` and no other text.
struct OptionsComboItemDesc
{
    OptionsItemDesc item;

    // 1 to kMaxOptionsChoices texts, none null. They should differ from each other as shown: VGUI2 tells a new choice by
    // its text.
    const char* const* choices = nullptr;
    std::uint32_t      choiceCount = 0;

    // The index of the choice shown, less than `choiceCount`.
    std::uint32_t selected = 0;
};

// A label and a slider, with its value beside it.
struct OptionsSliderItemDesc
{
    OptionsItemDesc item;

    // All finite, with minimum < maximum. The slider moves in steps from the minimum, at most kMaxOptionsSliderSteps of
    // them; the last one ends at the maximum and may be shorter.
    float minimum = 0.0f;
    float maximum = 1.0f;
    float step    = 0.1f;

    // Need not be on a step or within the range: the item keeps this value until the player moves the slider.
    float value = 0.0f;
};

// A label and a single-line text entry.
struct OptionsTextItemDesc
{
    OptionsItemDesc item;

    // Not null: UTF-8 text of at most `maxChars` characters, shown as it is, also when it starts with '#'.
    const char* text = nullptr;

    // The most characters the player can enter, 1 to kMaxOptionsTextChars.
    std::uint32_t maxChars = kMaxOptionsTextChars;
};

// A page a plugin adds to GameUI's options dialog (COptionsDialog), implemented by GameUI and lent to the plugin: while
// IGoldSrcOptionsDialog::AddPage's hook runs, and to the page's callbacks while they run.
//
// The page holds a list of items below the controls of the page's layout, in the order they were added.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcOptionsPage : public ::IBaseInterface
{
public:
    ~IGoldSrcOptionsPage() noexcept override = default;

    // Each adds an item at the end of the list. Returns kInvalidOptionsItemHandle for a description that breaks the
    // rules above, or out of memory.
    virtual OptionsItemHandle AddCheckItem(const OptionsCheckItemDesc& desc) noexcept   = 0;
    virtual OptionsItemHandle AddComboItem(const OptionsComboItemDesc& desc) noexcept   = 0;
    virtual OptionsItemHandle AddSliderItem(const OptionsSliderItemDesc& desc) noexcept = 0;
    virtual OptionsItemHandle AddTextItem(const OptionsTextItemDesc& desc) noexcept     = 0;

    // What the items show now. Each returns false, and leaves the output as it is, for a handle that is not one of the
    // page's items of that kind, or a null output.

    // Whether the check box is checked.
    virtual bool IsItemChecked(OptionsItemHandle handle) noexcept = 0;

    // The index of the combo box's choice.
    virtual bool GetItemSelection(OptionsItemHandle handle, std::uint32_t* selected) noexcept = 0;

    // The slider's value.
    virtual bool GetItemValue(OptionsItemHandle handle, float* value) noexcept = 0;

    // Copies the text entry's text to `buffer` as terminated UTF-8. Also returns false when it does not fit;
    // kMaxOptionsTextBytes always do.
    virtual bool GetItemText(OptionsItemHandle handle, char* buffer, std::uint32_t bufferBytes) noexcept = 0;
};

// What a page's apply callback did with the items.
enum class OptionsPageApplyResult : std::uint32_t
{
    // They could not be taken: GameUI keeps them as changed, so the next apply calls the callback again, and does not
    // restart.
    Failed,
    // They were taken.
    Applied,
    // They were taken, and the engine restarts to load them, as for GameUI's video page: GameUI sends `_restart` once
    // the dialog's pages have applied, once for all of them. The player is asked before only when the page's
    // needsRestart callback said so.
    Restart,
};

// Called when the options dialog applies its pages (OK or Apply) and this page's items changed since the page was added
// or last applied.
using OptionsPageApplyFn = OptionsPageApplyResult (*)(void* userData, IGoldSrcOptionsPage* page) noexcept;

// Whether applying what the page's items show now restarts the engine. Called before the options dialog applies its pages
// and only while this page's items changed as for OptionsPageApplyFn; it changes nothing. When it returns true, GameUI
// asks the player first, once for all the pages, and applies none of them when the player declines.
using OptionsPageNeedsRestartFn = bool (*)(void* userData, IGoldSrcOptionsPage* page) noexcept;

// A page of a plugin. Strings are borrowed for the duration of IGoldSrcOptionsDialog::AddPage.
struct OptionsPageDesc
{
    // The tab's text.
    const char* title = nullptr;

    // The page's layout: the text of a VGUI2 .res file (KeyValues) for the page, which positions the list of
    // items, the control named "ItemList", and may add controls of its own, such as a label; null keeps the list on the
    // whole page.
    const char* layout = nullptr;

    // Not null.
    OptionsPageApplyFn apply = nullptr;

    // Null for a page that never restarts the engine.
    OptionsPageNeedsRestartFn needsRestart = nullptr;

    // Goes back to the callbacks.
    void* userData = nullptr;
};

// GameUI's options dialog, implemented by GameUI and lent to the hooks of IGoldSrcOptionsDialogExt while they run.
// The dialog is made anew each time it opens, and its pages with it.
//
// ABI compatibility policy: as IGoldSrcOptionsPage.
class IGoldSrcOptionsDialog : public ::IBaseInterface
{
public:
    ~IGoldSrcOptionsDialog() noexcept override = default;

    // Adds a page after the dialog's pages. Returns the page, lent until the hook returns; null when `desc` has no
    // title or apply callback.
    virtual IGoldSrcOptionsPage* AddPage(const OptionsPageDesc& desc) noexcept = 0;
};

// Client-side whole-function hook around the adding of the pages of GameUI's options dialog, through which plugins add
// pages of their own: a hook calls CallNext for GameUI's pages, then IGoldSrcOptionsDialog::AddPage. Omitting CallNext
// leaves GameUI's pages out.
//
// GameUI runs the hooks with AddPages each time the dialog opens; nothing the hooks call aborts the frame. A dedicated
// server never loads GameUI.
//
// Provided natively by compatible engines (e.g. HLND2T) via CreateInterface().
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - Registering and unregistering are noexcept; AddPages is not, as the hooks it runs.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcOptionsDialogExt : public ::IBaseInterface
{
public:
    ~IGoldSrcOptionsDialogExt() noexcept override = default;

    virtual HookHandle RegisterAddPagesHook(
        HookCallbackFn<void, IGoldSrcOptionsDialog*> callback,
        void*                                        userData,
        std::int32_t                                 altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterAddPagesHook(HookHandle handle) noexcept = 0;

    // For GameUI: runs the hooks around `addPages`, which adds GameUI's own pages to `dialog`.
    virtual void AddPages(IGoldSrcOptionsDialog* dialog, void (*addPages)(IGoldSrcOptionsDialog* dialog)) = 0;
};

} // namespace goldsrcext
