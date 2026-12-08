#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name passed to the engine's CreateInterface factory.
inline constexpr const char* kGoldSrcOptionsDialogExtInterfaceName = "GoldSrcClientExt_OptionsDialog_002";

// The longest name of a check box of an IGoldSrcOptionsPage, in bytes without the terminator.
inline constexpr std::uint32_t kMaxOptionsItemNameBytes = 64;

// A page a plugin adds to GameUI's options dialog (COptionsDialog), implemented by GameUI and lent to the plugin: while
// IGoldSrcOptionsDialog::AddPage's hook runs, and to the page's apply callback while it runs.
//
// The page holds a list of check boxes, each with a status beside it, below the controls of the page's layout. Texts
// are a "#Token" of VGUI2's localization, or UTF-8 text; a plugin adds strings of its own to VGUI2's localization
// (ILocalize::AddString). Names are unique on a page, at most kMaxOptionsItemNameBytes bytes.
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

    // Adds a check box at the end of the list. Returns false for a null or too long name, a name the page has, or a
    // null text.
    virtual bool AddCheckItem(const char* name, const char* label, const char* status, bool checked) noexcept = 0;

    // Whether the check box of the name is checked now; false for a name the page does not have.
    virtual bool IsItemChecked(const char* name) noexcept = 0;
};

// What a page's apply callback did with the check boxes.
enum class OptionsPageApplyResult : std::uint32_t
{
    // They could not be taken: GameUI keeps them as changed, so the next apply calls the callback again, and does not
    // restart.
    Failed,
    // They were taken.
    Applied,
    // They were taken, and the engine restarts to load them, as for GameUI's video page: GameUI sends `_restart` once
    // the dialog's pages have applied, once for all of them.
    Restart,
};

// Called when the options dialog applies its pages (OK or Apply) and this page's check boxes changed since the page was
// added or last applied.
using OptionsPageApplyFn = OptionsPageApplyResult (*)(void* userData, IGoldSrcOptionsPage* page) noexcept;

// A page of a plugin. Strings are borrowed for the duration of IGoldSrcOptionsDialog::AddPage.
struct OptionsPageDesc
{
    // The tab's text.
    const char* title = nullptr;

    // The page's layout: the text of a VGUI2 .res file (KeyValues) for the page, which positions the list of check
    // boxes, the control named "ItemList", and may add controls of its own, such as a label; null keeps the list on the
    // whole page.
    const char* layout = nullptr;

    // Not null. `userData` goes back to it.
    OptionsPageApplyFn apply = nullptr;
    void*              userData = nullptr;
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
