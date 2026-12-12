/********************************************************************
	Minecraft: Pocket Edition - Decompilation Project
	Copyright (C) 2023 iProgramInCpp
	
	The following code is licensed under the BSD 1 clause license.
	SPDX-License-Identifier: BSD-1-Clause
 ********************************************************************/

#pragma once

class Timer
{
public:
	Timer();

	void advanceTime(bool paused);

	double getTimeS() const { return m_lastUpdateTime; }
	int getTimeMs() const { return int(m_lastUpdateTime * 1000.0); }

public:
	double m_lastUpdateTime;
	double m_lastSyncTime;
	double m_unprocessedTime;
	double m_deltaTime;
	float m_tickAdjustment;
	float m_ticksPerSecond;
	int m_ticks;
	float m_renderTicks;
	float m_timerSpeed;
	float m_partialTicks;
};

