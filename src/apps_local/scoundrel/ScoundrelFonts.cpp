#include "ScoundrelFonts.h"

#include <EpdFont.h>
#include <EpdFontFamily.h>
#include <GfxRenderer.h>

#include "fonts/scnd_body.h"
#include "fonts/scnd_large.h"
#include "fonts/scnd_logo.h"
#include "fonts/scnd_small.h"
#include "fonts/scnd_title.h"
#include "fonts/scnd_value.h"
#include "fonts/scnd_value_big.h"

namespace scoundrelfonts {
namespace {

EpdFont small(&scnd_small);
EpdFont body(&scnd_body);
EpdFont large(&scnd_large);
EpdFont value(&scnd_value);
EpdFont valueBig(&scnd_value_big);
EpdFont logo(&scnd_logo);
EpdFont title(&scnd_title);
// Point sizes give the line height each cut was made for (advanceY at
// FONT_RASTER_DPI).
EpdFontFamily smallFamily(9, &small);
EpdFontFamily bodyFamily(12, &body);
EpdFontFamily largeFamily(14, &large);
EpdFontFamily valueFamily(23, &value);
EpdFontFamily valueBigFamily(31, &valueBig);
EpdFontFamily logoFamily(27, &logo);
EpdFontFamily titleFamily(42, &title);
bool registered = false;

}  // namespace

void ensure(GfxRenderer& renderer) {
  if (registered) return;
  renderer.insertFont(kSmallId, smallFamily);
  renderer.insertFont(kBodyId, bodyFamily);
  renderer.insertFont(kLargeId, largeFamily);
  renderer.insertFont(kValueId, valueFamily);
  renderer.insertFont(kValueBigId, valueBigFamily);
  renderer.insertFont(kLogoId, logoFamily);
  renderer.insertFont(kTitleId, titleFamily);
  registered = true;
}

}  // namespace scoundrelfonts
