// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include "Common/FramePacer.h"
#include "Common/MessageStream.h"
#include "GameClient/MetaEvent.h"

TEST(SoloGameSpeedTest, KeyboardAndNumpadShortcutsKeepModifiedKeysSeparate)
{
	class TestMap : public MetaMap
	{
	public:
		using MetaMap::getMetaMapRec;
	} keys;
	// Supply the existing worker binding to avoid loading its localized description.
	keys.getMetaMapRec(GameMessage::MSG_META_SELECT_NEXT_IDLE_WORKER)->m_key = MK_I;
	MetaMap *previous = TheMetaMap;
	TheMetaMap = &keys;
	keys.generateMetaMap();
	TheMetaMap = previous;

	const auto expectKey = [&](GameMessage::Type command, MappableKeyType key, MappableKeyModState modifier) {
		const MetaMapRec *binding = keys.getMetaMapRec(command);
		EXPECT_EQ(binding->m_key, key);
		EXPECT_TRUE(binding->matchesKey(key, modifier));
		EXPECT_EQ(binding->m_modState, modifier);
		EXPECT_EQ(binding->m_transition, DOWN);
		EXPECT_NE(binding->m_usableIn & COMMANDUSABLE_GAME, 0);
	};
	expectKey(GameMessage::MSG_META_INCREASE_GAME_SPEED, MK_KPPLUS, NONE);
	expectKey(GameMessage::MSG_META_DECREASE_GAME_SPEED, MK_KPMINUS, NONE);
	expectKey(GameMessage::MSG_META_RESET_GAME_SPEED, MK_KPSTAR, NONE);
	expectKey(GameMessage::MSG_META_INCREASE_MAX_RENDER_FPS, MK_KPPLUS, CTRL);
	expectKey(GameMessage::MSG_META_DECREASE_LOGIC_TIME_SCALE, MK_KPMINUS, SHIFT_CTRL);

	auto *faster = keys.getMetaMapRec(GameMessage::MSG_META_INCREASE_GAME_SPEED);
	auto *slower = keys.getMetaMapRec(GameMessage::MSG_META_DECREASE_GAME_SPEED);
	auto *reset = keys.getMetaMapRec(GameMessage::MSG_META_RESET_GAME_SPEED);
	EXPECT_TRUE(faster->matchesKey(MK_EQUAL, NONE));
	EXPECT_TRUE(faster->matchesKey(MK_EQUAL, SHIFT));
	EXPECT_TRUE(slower->matchesKey(MK_MINUS, NONE));
	EXPECT_TRUE(reset->matchesKey(MK_BACKSPACE, NONE));
	EXPECT_FALSE(faster->matchesKey(MK_EQUAL, CTRL));
	EXPECT_FALSE(faster->matchesKey(MK_KPPLUS, SHIFT));
	EXPECT_FALSE(slower->matchesKey(MK_MINUS, ALT));
	EXPECT_FALSE(reset->matchesKey(MK_BACKSPACE, SHIFT_CTRL));
	EXPECT_FALSE(keys.getMetaMapRec(GameMessage::MSG_META_INCREASE_MAX_RENDER_FPS)->matchesKey(MK_EQUAL, CTRL));

	faster->m_key = MK_I;
	EXPECT_FALSE(faster->matchesKey(MK_EQUAL, NONE));
	EXPECT_TRUE(faster->matchesKey(MK_I, NONE));
}

TEST(SoloGameSpeedTest, OnlyCampaignAndSkirmish)
{
	EXPECT_TRUE(SoloGameSpeed::allowed(GAME_SINGLE_PLAYER, false));
	EXPECT_TRUE(SoloGameSpeed::allowed(GAME_SKIRMISH, false));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_SINGLE_PLAYER, true));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_SKIRMISH, true));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_LAN, false));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_INTERNET, false));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_REPLAY, false));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_SHELL, false));
	EXPECT_FALSE(SoloGameSpeed::allowed(GAME_NONE, false));
}

TEST(SoloGameSpeedTest, FirstKeyUsesExistingSpeedAndResetMeansNormal)
{
	SoloGameSpeed speed;
	EXPECT_FALSE(speed.active());
	speed.select(SoloGameSpeed::Slower, 30);
	EXPECT_STREQ(speed.label(), L"0.75x");
	speed.select(SoloGameSpeed::Normal, 15);
	EXPECT_STREQ(speed.label(), L"1x");
	EXPECT_FLOAT_EQ(speed.logicFps(), 30);
	speed.clear();
	speed.select(SoloGameSpeed::Faster, 30);
	EXPECT_STREQ(speed.label(), L"1.5x");
	speed.clear();
	speed.select(SoloGameSpeed::Faster, 60);
	EXPECT_STREQ(speed.label(), L"3x");
	speed.clear();
	speed.select(SoloGameSpeed::Slower, 20);
	EXPECT_STREQ(speed.label(), L"0.5x");
	speed.clear();
	EXPECT_FALSE(speed.active());
	EXPECT_STREQ(speed.label(), L"");
}

TEST(SoloGameSpeedTest, AllRatesAtMultipleRenderCaps)
{
	const float rates[] = {3, 7.5f, 15, 22.5f, 30, 45, 60, 90, 150, 300};
	for (int renderFps : {15, 30, 60, 144, 240})
	{
		SoloGameSpeed speed;
		speed.select(SoloGameSpeed::Slower, 1);
		for (float rate : rates)
		{
			ASSERT_FLOAT_EQ(speed.logicFps(), rate);
			int ticks = 0;
			for (int frame = 0; frame < 10 * renderFps; ++frame)
				ticks += speed.consumeSteps(1.0f / renderFps);
			EXPECT_NEAR(ticks, rate * 10, 1) << rate << " at " << renderFps;
			speed.select(SoloGameSpeed::Faster, 30);
		}
		EXPECT_STREQ(speed.label(), L"10x");
		for (int i = 0; i < 12; ++i)
			speed.select(SoloGameSpeed::Slower, 30);
		EXPECT_STREQ(speed.label(), L"0.1x");
	}
}

TEST(SoloGameSpeedTest, StallAndSpeedChangesDoNotBuildUpWork)
{
	SoloGameSpeed speed;
	speed.select(SoloGameSpeed::Slower, 1000);
	EXPECT_EQ(speed.consumeSteps(5.0f), 20);
	EXPECT_EQ(speed.consumeSteps(0.0f), 0);
	EXPECT_EQ(speed.consumeSteps(1.0f / 30), 10);
	speed.select(SoloGameSpeed::Normal, 30);
	EXPECT_EQ(speed.consumeSteps(1.0f / 60), 0);
	speed.select(SoloGameSpeed::Slower, 30);
	EXPECT_EQ(speed.consumeSteps(1.0f / 30), 0);
	EXPECT_EQ(speed.consumeSteps(1.0f / 30), 1);
}
