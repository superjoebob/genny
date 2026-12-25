#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "lib/vstguifwd.h"
#include "lib/cpoint.h"
#include "lib/platform/platform_x11.h"

namespace VSTGUI {
class CFrame;
}

namespace GennyUi {

// ---------------------------------------------------------------------------
// Platform helpers used by the Genny UI code (replacing the Win32 menu/dialog
// helpers). All functions must be called from the UI thread (or post to it).
// ---------------------------------------------------------------------------

struct MenuEntry
{
	int id = 0;
	std::string title;
	bool separator = false;
	bool disabled = false;

	MenuEntry () = default;
	MenuEntry (int id_, std::string title_, bool disabled_ = false)
	: id (id_), title (std::move (title_)), separator (false), disabled (disabled_)
	{
	}
	static MenuEntry separatorEntry ()
	{
		MenuEntry e;
		e.separator = true;
		return e;
	}
};

// Shows a VSTGUI context menu at the current mouse position. onSelect is
// called with the id of the selected entry (not called if dismissed).
void showContextMenu (VSTGUI::CFrame* frame, std::vector<MenuEntry> entries,
                      std::function<void (int)> onSelect);

// Returns the mouse position relative to the plugin frame.
VSTGUI::CPoint getMousePosition (VSTGUI::CFrame* frame);

// Shows a small modal text prompt (zenity/kdialog). ok is set accordingly.
std::string promptText (const std::string& title, const std::string& initial, bool& ok);

// Minimal INI reader compatible with GetPrivateProfileStringA.
// When key == nullptr, all key names of the section are written NUL separated
// (plus a final NUL) into out and the number of characters written (excluding
// the final extra NUL) is returned.
int getPrivateProfileString (const char* section, const char* key, const char* defaultVal,
                             char* out, int outSize, const char* filename);

// ---------------------------------------------------------------------------
// Dedicated VSTGUI/X11 run loop thread shared by all Genny editor instances.
// ---------------------------------------------------------------------------

void retainUi ();
void releaseUi ();
void postToUi (std::function<void ()> fn);
void postToUiAndWait (std::function<void ()> fn);
bool isUiThread ();
void runOnUi (std::function<void ()> fn);
VSTGUI::SharedPointer<VSTGUI::X11::IRunLoop> getRunLoop ();

// Simple repeating timer running on the UI thread. Returns an id (0 on failure).
uint64_t addUiTimer (uint64_t intervalMs, std::function<void ()> callback);
void removeUiTimer (uint64_t id);

} // namespace GennyUi
