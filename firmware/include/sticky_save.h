#pragma once

#include <Preferences.h>
#include "backgammon_flow.h"

namespace sticky {

struct SavedGame {
  uint32_t version;
  backgammon::Game game;
  backgammon::Difficulty difficulty;
};

enum class LoadResult { Missing, Loaded, Error };

class SaveStore {
 public:
  LoadResult load(SavedGame& result) {
    Preferences prefs;
    if (!prefs.begin("backgammon", false)) return LoadResult::Error;
    if (!prefs.isKey("game")) {
      prefs.end();
      return LoadResult::Missing;
    }
    SavedGame candidate{};
    const bool read = prefs.getBytesLength("game") == sizeof(candidate) &&
                      prefs.getBytes("game", &candidate, sizeof(candidate)) == sizeof(candidate);
    prefs.end();
    if (!read || candidate.version != 1 || candidate.difficulty > backgammon::Difficulty::Hard ||
        !backgammon::plausible(candidate.game) || backgammon::over(candidate.game))
      return LoadResult::Error;
    result = candidate;
    return LoadResult::Loaded;
  }

  bool save(const backgammon::Game& game, backgammon::Difficulty difficulty) {
    if (!backgammon::plausible(game) || backgammon::over(game)) return false;
    const SavedGame state{1, game, difficulty};
    Preferences prefs;
    if (!prefs.begin("backgammon", false)) return false;
    const bool ok = prefs.putBytes("game", &state, sizeof(state)) == sizeof(state);
    prefs.end();
    return ok;
  }

  bool clear() {
    Preferences prefs;
    if (!prefs.begin("backgammon", false)) return false;
    const bool ok = !prefs.isKey("game") || prefs.remove("game");
    prefs.end();
    return ok;
  }
};

}  // namespace sticky
