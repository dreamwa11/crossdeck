#pragma once

// The chrome the storytelling tools share (Prompts, Turns, Map Crawl): the
// CrossDeck title with its way back, buttons drawn as rounded boxes, and the
// plain rects they remember for touch. Black on white only, so they read the
// same on the PaperMono and the X4 Pro.

#include <GfxRenderer.h>

namespace story {

struct Hit {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  bool has(int px, int py) const { return w > 0 && px >= x && px < x + w && py >= y && py < y + h; }
};

// The screen's side margin, and the first row the title may use.
int side();

// The title with a back arrow before it, as on Games & Apps. Returns the first
// row below it; `back` becomes the tappable title.
int drawTitle(const GfxRenderer& renderer, const char* title, Hit& back);

// A button: outlined, or solid black with white text when `solid`. Its rect is
// returned as the hit.
Hit drawButton(const GfxRenderer& renderer, int x, int y, int w, int h, const char* label, bool solid = false,
               int font = 0);

// Text in up to `maxLines` lines centred in a box, cut with an ellipsis.
void drawWrapped(const GfxRenderer& renderer, int font, int x, int y, int w, int h, const char* text, int maxLines,
                 bool bold = false);

// Text cut with an ellipsis to fit `w`.
void drawFitted(const GfxRenderer& renderer, int font, int x, int y, int w, const char* text, bool black = true,
                bool bold = false);

// The card, for the tools' saves: a whole small file into `buffer` (NUL ended;
// false when missing or empty), and a string written whole.
bool readFile(const char* path, char* buffer, int size);
void writeFile(const char* path, const char* text);

}  // namespace story
