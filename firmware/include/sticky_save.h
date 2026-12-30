#pragma once

#include <Preferences.h>
#include "backgammon_flow.h"

namespace sticky {

struct SavedGame {
  uint32_t version;
  backgammon::Game game;
  backgammon::Difficulty difficulty;
};

struct Statistics {
  uint32_t won = 0;
  uint32_t lost = 0;
  uint32_t points = 0;
  uint32_t opponentPoints = 0;
};

struct StoredState {
  uint32_t version = 2;
  Statistics stats{};
  SavedGame saved{};
  uint8_t hasGame = 0;
};

enum class LoadResult { Missing, Loaded, Error };

class SaveStore {
 public:
  LoadResult load(StoredState& result) {
    Preferences prefs;
    if (!prefs.begin("backgammon", false)) return LoadResult::Error;
    if (prefs.isKey("state")) {
      StoredState candidate{};
      const bool read = prefs.getBytesLength("state") == sizeof(candidate) &&
                        prefs.getBytes("state", &candidate, sizeof(candidate)) == sizeof(candidate);
      prefs.end();
      if (!read || (candidate.version != 1 && candidate.version != 2) || candidate.hasGame > 1 ||
          (candidate.hasGame && !validGame(candidate.saved))) return LoadResult::Error;
      if (candidate.version == 1) {
        if (candidate.hasGame) migrateDifficulty(candidate.saved);
        candidate.version = 2;
      }
      result = candidate;
      return LoadResult::Loaded;
    }
    if (!prefs.isKey("game")) {
      prefs.end();
      return LoadResult::Missing;
    }
    SavedGame candidate{};
    const bool read = prefs.getBytesLength("game") == sizeof(candidate) &&
                      prefs.getBytes("game", &candidate, sizeof(candidate)) == sizeof(candidate);
    prefs.end();
    if (!read || !validGame(candidate)) return LoadResult::Error;
    migrateDifficulty(candidate);
    result.saved = candidate;
    result.hasGame = 1;
    return LoadResult::Loaded;
  }

  bool save(const StoredState& state) {
    if (state.version != 2 || state.hasGame > 1 ||
        (state.hasGame && !validGame(state.saved))) return false;
    Preferences prefs;
    if (!prefs.begin("backgammon", false)) return false;
    const bool ok = prefs.putBytes("state", &state, sizeof(state)) == sizeof(state);
    prefs.end();
    return ok;
  }

 private:
  static void migrateDifficulty(SavedGame& saved) {
    saved.difficulty = saved.difficulty == backgammon::Difficulty::Hard
        ? backgammon::Difficulty::Medium : backgammon::Difficulty::Easy;
  }
  static bool validGame(const SavedGame& candidate) {
    return candidate.version == 1 && candidate.difficulty <= backgammon::Difficulty::Hard &&
           backgammon::plausible(candidate.game) && !backgammon::over(candidate.game);
  }
};

}  // namespace sticky
