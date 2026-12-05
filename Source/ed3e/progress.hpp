#pragma once

#include <cstdint>
#include <string_view>

namespace devilution {

/** @brief Number of difficulties ed-3e tracks (normal, nightmare, hell). */
constexpr int Ed3eDifficultyCount = 3;
/** @brief Number of Diablo quests tracked per difficulty. */
constexpr int Ed3eQuestCount = 16;

enum class Ed3eDifficulty : uint8_t {
	Normal = 0,
	Nightmare = 1,
	Hell = 2,
};

/** @brief Snapshot of one quest in one difficulty. */
struct Ed3eQuestProgress {
	uint8_t active;
	uint8_t level;
	uint8_t var1;
	uint8_t var2;
	uint8_t log;
	int16_t msg;
};

/** @brief Everything ed-3e persists for a single difficulty. */
struct Ed3eDifficultyProgress {
	/** 1 once Diablo has been killed in this difficulty. */
	uint8_t completed;
	/** 1 once the unholy altar / level 16 is permanently open in this difficulty. */
	uint8_t altarOpen;
	/** 1 once the archbishop's staff may no longer spawn on level 15. */
	uint8_t staffGone;
	/** Bit mask of unlocked waypoints. */
	uint8_t waypoints;
	Ed3eQuestProgress quests[Ed3eQuestCount];
};

extern Ed3eDifficultyProgress Ed3eProgress[Ed3eDifficultyCount];
extern uint8_t Ed3eActiveDifficulty;
/** @brief Set when the player picked a difficulty this session; the saved value must not override it. */
extern bool Ed3eDifficultyLocked;
/** @brief Kill level stored in the save's ed-3e block (0 = Diablo never beaten). */
extern uint8_t Ed3eSavedKillLevel;
/** @brief Expert (hardcore) flag stored in the save's ed-3e block. */
extern bool Ed3eSavedHardcore;
/**
 * @brief The hero's title rank (0 = none, 1..3 ordinary, 4..6 expert).
 *
 * Stored on its own so it can only ever be raised by an actual Diablo kill. Deriving it from
 * other fields was unreliable: they are shared with data written by other versions of the game.
 */
extern uint8_t Ed3eTitleRankValue;

/** @brief Copy the live quest state into the active difficulty's progress slot. */
void Ed3eCaptureProgress();
/** @brief Copy the active difficulty's progress slot into the live quest state. */
void Ed3eApplyProgress();
/** @brief Writes the live quest table (every quest with a set level) to the log. */
void Ed3eLogQuestState(std::string_view why);

/** @brief Reset every difficulty to a new-game state. */
void Ed3eResetProgress();

/** @brief Reads the stored title rank of one character without touching the session state. */
uint8_t Ed3eReadHeroTitleRank(int saveNumber);

/**
 * @brief Loads the saved difficulty progress of one character, for the difficulty menu.
 *
 * Progress is stored per character, so the menu has to look at the save of the character that
 * was just selected: a character that has not finished a difficulty must not be offered the
 * next one because another character finished it. A character without progress starts from an
 * empty table.
 */
void Ed3eLoadProgressForMenu(int saveNumber);

[[nodiscard]] inline Ed3eDifficultyProgress &Ed3eCurrentProgress()
{
	return Ed3eProgress[Ed3eActiveDifficulty];
}

} // namespace devilution
