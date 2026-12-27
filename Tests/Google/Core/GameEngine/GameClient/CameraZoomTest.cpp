// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>

#include "Common/GlobalData.h"
#include "GameClient/LookAtXlat.h"
#include "GameLogic/TerrainLogic.h"
#include "W3DDevice/GameClient/W3DView.h"

class CameraZoomTest : public testing::Test
{
protected:
	void SetUp() override
	{
		m_previous = TheWritableGlobalData;
		m_previousTerrain = TheTerrainLogic;
		TheTerrainLogic = &m_flatTerrain;
		TheWritableGlobalData = NEW GlobalData;
		TheWritableGlobalData->m_cameraHeight = 232.0f;
		TheWritableGlobalData->m_maxCameraHeight = 310.0f;
		TheWritableGlobalData->m_minCameraHeight = 120.0f;
		m_view.View::init();
		m_view.setZoomToDefault();
	}

	void TearDown() override
	{
		delete TheWritableGlobalData;
		TheWritableGlobalData = m_previous;
		TheTerrainLogic = m_previousTerrain;
	}

	GlobalData *m_previous;
	TerrainLogic *m_previousTerrain;
	TerrainLogic m_flatTerrain;
	W3DView m_view;
};

TEST_F(CameraZoomTest, ManualRangeAndReset)
{
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 310.0f);
	for (int i = 0; i < 25; ++i)
		m_view.zoom(View::ZoomHeightPerSecond);
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 1550.0f);
	m_view.zoom(10.0f);
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 1550.0f);
	m_view.setZoomToDefault();
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 310.0f);
	EXPECT_FLOAT_EQ(m_view.getZoom(), 1.0f);
	m_view.zoom(-1000.0f);
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 120.0f);
}

TEST_F(CameraZoomTest, FractionalWheelInputIsReversibleAcrossDefaultHeight)
{
	m_view.zoom(-2.5f);
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 307.5f);
	m_view.zoom(10.0f);
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 347.5f);
	m_view.zoom(-10.0f);
	EXPECT_FLOAT_EQ(m_view.getHeightAboveGround(), 307.5f);
}

TEST_F(CameraZoomTest, ScriptedCameraKeepsOriginalLimit)
{
	m_view.zoom(1000.0f);
	View &view = m_view;
	view.setUserControlled(false);
	EXPECT_FLOAT_EQ(view.getHeightAboveGround(), 310.0f);
	view.setHeightAboveGround(500.0f);
	EXPECT_FLOAT_EQ(view.getHeightAboveGround(), 310.0f);
	view.setZoomLimited(false);
	view.setHeightAboveGround(500.0f);
	EXPECT_FLOAT_EQ(view.getHeightAboveGround(), 500.0f);
}

TEST(CameraScrollTest, SpeedRampsFromRestToFullOnAllFourEdges)
{
	for (int distance = 20; distance >= 0; --distance)
	{
		const float speed = (20 - distance) / 20.0f;
		const auto left = LookAtTranslator::getScreenEdgeScroll({distance, 500}, 1600, 1000);
		const auto right = LookAtTranslator::getScreenEdgeScroll({1599 - distance, 500}, 1600, 1000);
		const auto top = LookAtTranslator::getScreenEdgeScroll({800, distance}, 1600, 1000);
		const auto bottom = LookAtTranslator::getScreenEdgeScroll({800, 999 - distance}, 1600, 1000);
		EXPECT_FLOAT_EQ(left.x, -speed);
		EXPECT_FLOAT_EQ(right.x, speed);
		EXPECT_FLOAT_EQ(top.y, -speed);
		EXPECT_FLOAT_EQ(bottom.y, speed);
		EXPECT_FLOAT_EQ(left.y, 0.0f);
		EXPECT_FLOAT_EQ(bottom.x, 0.0f);
	}
}

TEST(CameraScrollTest, CornersSteerWithoutIncreasingSpeed)
{
	const auto corner = LookAtTranslator::getScreenEdgeScroll({0, 999}, 1600, 1000);
	EXPECT_FLOAT_EQ(corner.length(), 1.0f);
	EXPECT_FLOAT_EQ(corner.x, -corner.y);
	EXPECT_LT(corner.x, 0.0f);
	const auto turn = LookAtTranslator::getScreenEdgeScroll({10, 15}, 1600, 1000);
	EXPECT_FLOAT_EQ(turn.length(), 0.5f);
	EXPECT_FLOAT_EQ(turn.x, 2.0f * turn.y);
}

TEST(CameraScrollTest, BandScalesWithShorterDimensionAndHandlesDisplayBounds)
{
	EXPECT_TRUE(LookAtTranslator::getScreenEdgeScroll({43, 500}, 4096, 2160).is(0));
	EXPECT_FLOAT_EQ(LookAtTranslator::getScreenEdgeScroll({42, 500}, 4096, 2160).x, -1.0f / 43);
	EXPECT_TRUE(LookAtTranslator::getScreenEdgeScroll({42, 500}, 3440, 1440).is(0));
	EXPECT_FLOAT_EQ(LookAtTranslator::getScreenEdgeScroll({1920, 540}, 1920, 1080).x, 1.0f);
	EXPECT_TRUE(LookAtTranslator::getScreenEdgeScroll({0, 0}, 0, 0).is(0));
}
