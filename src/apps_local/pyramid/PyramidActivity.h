#pragma once

// Pyramid on the device: the shared patience screens plus this game's table.

#include "../patience/PatienceActivity.h"
#include "PyramidCore.h"

class PyramidActivity final : public PatienceActivity {
 public:
  PyramidActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : PatienceActivity("Pyramid", renderer, mappedInput) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

 protected:
  const char* savePath() const override;
  void startGame(uint32_t seed) override;
  Over over() const override;
  int serializeGame(char* out, int size) const override;
  bool parseGame(const char* in) override;
  void buildBoard(toybox::Screen& screen) override;
  void onAction(int action, int value) override;
  bool clearSelection() override;
  int settingRows() const override { return 1; }
  void settingLabel(int row, char* out, int size) const override;
  void onSetting(int row) override;
  pk::MenuSpec menu() const override;
  const pk::RulesPage* rules(int& n) const override;
  pk::EndSpec ending() const override;

 private:
  pyramid::Level level() const;
  void tap(int place);

  pyramid::Game game{};
  uint8_t sel[2] = {};
  int nSel = 0;
  char note[96] = "";
};
