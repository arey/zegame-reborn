// SPDX-License-Identifier: GPL-3.0-or-later
//
// Multiplayer messages: nothing to show while ZG_MULTIPLAYER is OFF.
// Reference: legacy/multiplayer/MPMonitor.cpp.
#include "win32_compat.h"

#include "MPMonitor.h"

MPMonitor* g_pMPMonitor = nullptr;

MPMonitor::MPMonitor()
    : m_pSession(nullptr), m_pScreen(nullptr), m_iClientConnection(MONITOR_NONE),
      m_dwClientConnectionDisplayTime(0), m_iNbPlayers(MONITOR_NONE), m_dwNbPlayersDisplayTime(0),
      m_iClientAlreadyConnected(MONITOR_NONE), m_dwClientAlreadyConnectedDisplayTime(0),
      m_iClientDisplayingIndex(0), m_iPlayerExit(MONITOR_NONE), m_szPlayerExitText{},
      m_dwPlayerExitDisplayTime(0), m_iPlayerEnter(MONITOR_NONE), m_szPlayerEnterText{},
      m_dwPlayerEnterDisplayTime(0) {}

MPMonitor::~MPMonitor() {}
void MPMonitor::Update() {}

void InitGame_MPMonitor() {
    g_pMPMonitor = new MPMonitor();
}

void CloseGame_MPMonitor() {
    delete g_pMPMonitor;
    g_pMPMonitor = nullptr;
}
