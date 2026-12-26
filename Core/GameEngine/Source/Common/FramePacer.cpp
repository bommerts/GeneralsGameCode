/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "PreRTS.h"

#include "Common/FramePacer.h"

#include "GameClient/View.h"

#include "GameLogic/GameLogic.h"
#include "GameLogic/ScriptEngine.h"

#include "GameNetwork/NetworkDefs.h"
#include "GameNetwork/NetworkInterface.h"

#include <Utility/algorithm_adapter.h>


FramePacer* TheFramePacer = nullptr;

namespace
{
	struct SpeedPreset
	{
		Real multiplier;
		const wchar_t *label;
	};

	const SpeedPreset s_speeds[] = {
		{0.1f, L"0.1x"}, {0.25f, L"0.25x"}, {0.5f, L"0.5x"}, {0.75f, L"0.75x"},
		{1.0f, L"1x"}, {1.5f, L"1.5x"}, {2.0f, L"2x"}, {3.0f, L"3x"},
		{5.0f, L"5x"}, {10.0f, L"10x"}
	};
}

Bool SoloGameSpeed::allowed(GameMode mode, Bool networked)
{
	return !networked && (mode == GAME_SINGLE_PLAYER || mode == GAME_SKIRMISH);
}

void SoloGameSpeed::select(Change change, Real currentFps)
{
	const Real fps = active() ? logicFps() : currentFps;
	const Int last = ARRAY_SIZE(s_speeds) - 1;
	if (change == Slower)
	{
		m_index = last;
		while (m_index > 0 && logicFps() >= fps)
			--m_index;
	}
	else
	{
		m_index = 0;
		while (m_index < last && (change == Normal ? s_speeds[m_index].multiplier < 1.0f : logicFps() <= fps))
			++m_index;
	}
	m_fraction = 0.0;
}

Real SoloGameSpeed::logicFps() const
{
	return active() ? s_speeds[m_index].multiplier * LOGICFRAMES_PER_SECONDS_REAL : 0.0f;
}

const wchar_t *SoloGameSpeed::label() const
{
	return active() ? s_speeds[m_index].label : L"";
}

Int SoloGameSpeed::consumeSteps(Real seconds)
{
	// Keep fractional ticks for 0.25x and 0.75x. Bound work after a stall so the
	// game always returns to input and rendering, even at 10x on a large map.
	m_fraction += std::min(seconds * logicFps(), 20.0f);
	const Int steps = static_cast<Int>(m_fraction);
	m_fraction -= steps;
	return steps;
}

Bool FramePacer::hasSoloSpeed() const
{
	return m_soloSpeed.active() && TheGameLogic &&
		SoloGameSpeed::allowed(TheGameLogic->getGameMode(), TheNetwork != nullptr);
}

void FramePacer::changeSoloSpeed(SoloGameSpeed::Change change)
{
	if (!TheGameLogic || !SoloGameSpeed::allowed(TheGameLogic->getGameMode(), TheNetwork != nullptr))
		return;

	const Real current = getActualLogicTimeScaleFps(IgnoreFrozenTime | IgnoreHaltedGame);
	m_soloSpeed.select(change, std::min(current, (Real)getFramesPerSecondLimit()));
}

Int FramePacer::consumeSoloSteps()
{
	// Run frozen script updates and single-frame stepping at their original cadence.
	if (!hasSoloSpeed() || isTimeFrozen() || TheGameLogic->getGamePauseFrame() == TheGameLogic->getFrame() + 1)
		return 1;
	return m_soloSpeed.consumeSteps(getUpdateTime());
}

FramePacer::FramePacer()
{
	// Set the time slice size to 1 ms.
	timeBeginPeriod(1);

	m_maxFPS = BaseFps;
	m_logicTimeScaleFPS = LOGICFRAMES_PER_SECOND;
	m_updateTime = 1.0f / (Real)BaseFps; // initialized to something to avoid division by zero on first use
	m_logicFramePhase = 1.0f;
	m_enableFpsLimit = FALSE;
	m_enableLogicTimeScale = FALSE;
	m_isTimeFrozen = FALSE;
	m_isGameHalted = FALSE;
}

FramePacer::~FramePacer()
{
	// Restore the previous time slice for Windows.
	timeEndPeriod(1);
}

void FramePacer::update()
{
	// Uses a high resolution counter to cap the frame rate more accurately to the desired limit than retail did.
	const UnsignedInt maxFps = getActualFramesPerSecondLimit();
	m_updateTime = m_frameRateLimit.wait(maxFps);

	if (TheGameLogic != nullptr)
	{
		// Set or advance the logic frame phase by the render step that the next update will draw.
		// It is capped at a whole logic frame, because the render steps in between can add up to more than one.
		// Consumers are expected to interpolate towards the next logic frame and not extrapolate past it.
		const Real timeScale = getActualLogicTimeScaleOverFpsRatio();

		if (TheGameLogic->hasUpdated())
		{
			m_logicFramePhase = timeScale;
		}
		else
		{
			m_logicFramePhase = std::min(m_logicFramePhase + timeScale, 1.0f);
		}
	}
}

void FramePacer::reset()
{
	m_frameRateLimit.reset();
	m_updateTime = 1.0f / (Real)getActualFramesPerSecondLimit();
	m_logicFramePhase = 1.0f;
}

void FramePacer::setFramesPerSecondLimit( Int fps )
{
	DEBUG_LOG(("FramePacer::setFramesPerSecondLimit() - setting max fps to %d (TheGlobalData->m_useFpsLimit == %d)", fps, TheGlobalData->m_useFpsLimit));
	m_maxFPS = fps;
}

Int FramePacer::getFramesPerSecondLimit()  const
{
	return m_maxFPS;
}

void FramePacer::enableFramesPerSecondLimit( Bool enable )
{
	m_enableFpsLimit = enable;
}

Bool FramePacer::isFramesPerSecondLimitEnabled() const
{
	return m_enableFpsLimit;
}

Bool FramePacer::isActualFramesPerSecondLimitEnabled() const
{
	Bool allowFpsLimit = true;

	if (TheTacticalView != nullptr)
	{
		allowFpsLimit &= TheTacticalView->getTimeMultiplier()<=1 && !TheScriptEngine->isTimeFast();
	}

	if (TheGameLogic != nullptr)
	{
#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
		allowFpsLimit &= !(!TheGameLogic->isGamePaused() && TheGlobalData->m_TiVOFastMode);
#else	//always allow this cheat key if we're in a replay game.
		allowFpsLimit &= !(!TheGameLogic->isGamePaused() && TheGlobalData->m_TiVOFastMode && TheGameLogic->isInReplayGame());
#endif
	}

	allowFpsLimit &= TheGlobalData->m_useFpsLimit;
	allowFpsLimit &= isFramesPerSecondLimitEnabled();

	return allowFpsLimit;
}

Int FramePacer::getActualFramesPerSecondLimit() const
{
	return isActualFramesPerSecondLimitEnabled() ? getFramesPerSecondLimit() : RenderFpsPreset::UncappedFpsValue;
}

Real FramePacer::getUpdateTime()  const
{
	return m_updateTime;
}

Real FramePacer::getUpdateFps()  const
{
	return 1.0f / m_updateTime;
}

Real FramePacer::getBaseOverUpdateFpsRatio(Real minUpdateFps)
{
	// Update fps is floored to default 5 fps, 200 ms.
	// Useful to prevent insane ratios on frame spikes/stalls.
	return (Real)BaseFps / std::max(getUpdateFps(), minUpdateFps);
}

void FramePacer::setTimeFrozen(Bool frozen)
{
	m_isTimeFrozen = frozen;
}

void FramePacer::setGameHalted(Bool halted)
{
	m_isGameHalted = halted;
}

Bool FramePacer::isTimeFrozen() const
{
	return m_isTimeFrozen;
}

Bool FramePacer::isGameHalted() const
{
	return m_isGameHalted;
}

Bool FramePacer::isLogicFastForwarding() const
{
#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
	return TheGlobalData->m_TiVOFastMode;
#else
	return TheGlobalData->m_TiVOFastMode && TheGameLogic->isInReplayGame();
#endif
}

void FramePacer::setLogicTimeScaleFps( Int fps )
{
	m_logicTimeScaleFPS = fps;
}

Int FramePacer::getLogicTimeScaleFps() const
{
	return m_logicTimeScaleFPS;
}

void FramePacer::enableLogicTimeScale( Bool enable )
{
	m_enableLogicTimeScale = enable;
}

Bool FramePacer::isLogicTimeScaleEnabled() const
{
	return m_enableLogicTimeScale;
}

Real FramePacer::getActualLogicTimeScaleFps(LogicTimeQueryFlags flags) const
{
	if (m_isTimeFrozen && (flags & IgnoreFrozenTime) == 0)
	{
		return 0;
	}

	if (m_isGameHalted && (flags & IgnoreHaltedGame) == 0)
	{
		return 0;
	}

	if (TheNetwork != nullptr)
	{
		return TheNetwork->getFrameRate();
	}

	if (hasSoloSpeed() && !m_isTimeFrozen)
		return m_soloSpeed.logicFps();

	if (isLogicTimeScaleEnabled())
	{
		return getLogicTimeScaleFps();
	}

	// Returns uncapped value to align with the render update as per the original game behavior.
	return RenderFpsPreset::UncappedFpsValue;
}

Real FramePacer::getActualLogicTimeScaleRatio(LogicTimeQueryFlags flags) const
{
	return (Real)getActualLogicTimeScaleFps(flags) / LOGICFRAMES_PER_SECONDS_REAL;
}

Real FramePacer::getActualLogicTimeScaleOverFpsRatio(LogicTimeQueryFlags flags) const
{
	// Clamps ratio to min 1, because the logic frame rate is currently capped by the render frame rate.
	return std::min((Real)getActualLogicTimeScaleFps(flags) / getUpdateFps(), 1.0f);
}

Real FramePacer::getLogicTimeStepSeconds(LogicTimeQueryFlags flags) const
{
	return SECONDS_PER_LOGICFRAME_REAL * getActualLogicTimeScaleOverFpsRatio(flags);
}

Real FramePacer::getLogicTimeStepMilliseconds(LogicTimeQueryFlags flags) const
{
	return MSEC_PER_LOGICFRAME_REAL * getActualLogicTimeScaleOverFpsRatio(flags);
}

Real FramePacer::getLogicFramePhase() const
{
	return m_logicFramePhase;
}
