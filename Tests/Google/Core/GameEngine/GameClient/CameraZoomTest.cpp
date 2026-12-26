// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>

#include "Common/GlobalData.h"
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
