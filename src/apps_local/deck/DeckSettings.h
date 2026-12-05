#pragma once

// Settings in tabs, while CrossDeck is the UI theme: the six sections along the
// top as tabs, an icon over each name, the open one joined to its list.
//
// CrossPlay's Settings is a list of sections that each open a list of their
// own. CrossDeck keeps both screens and hides the first: its section list opens
// the remembered tab straight away and goes Home when the tab is left, and a
// tab asks for its neighbour by finishing with a request here.

class GfxRenderer;

namespace deck {

// Draws the tabs under the status band with `current` open; returns the y the
// list should start at.
int drawSettingsTabs(const GfxRenderer& renderer, int current);
// The bottom of the tabs, without drawing them.
int settingsTabsBottom();
// The tab under (x, y), as last drawn, or -1.
int settingsTabAt(int x, int y);

// The tab Settings opens on: the one open when it was last left.
int settingsTab();
void rememberSettingsTab(int tab);

// A tab asks for another before finishing; the section list takes it.
void requestSettingsTab(int tab);
int takeSettingsTab();

}  // namespace deck
