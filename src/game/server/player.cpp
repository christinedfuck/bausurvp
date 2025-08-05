/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "player.h"
#include "entities/character.h"
#include "gamecontext.h"
#include "gamecontroller.h"
#include "score.h"

#include <base/system.h>

#include <engine/antibot.h>
#include <engine/server.h>
#include <engine/shared/config.h>

#include <game/gamecore.h>
#include <game/teamscore.h>
#include <game/server/gamemodes/bausur/bausur.h>

MACRO_ALLOC_POOL_ID_IMPL(CPlayer, MAX_CLIENTS)

IServer *CPlayer::Server() const { return m_pGameServer->Server(); }

CPlayer::CPlayer(CGameContext *pGameServer, uint32_t UniqueClientId, int ClientId, int Team) :
	m_UniqueClientId(UniqueClientId)
{
	m_pGameServer = pGameServer;
	m_RespawnTick = Server()->Tick(); // ddnet-insta
	m_HasGhostCharInGame = false; // ddnet-insta
	m_ClientId = ClientId;
	m_Team = Team;
	m_NumInputs = 0;
	m_Spawning = false;
	m_LastBotEmoteTick = 0;  
	m_NextBotEmoteDelay = 0;
	m_LastBotMessageTick = 0;    
	m_NextBotMessageDelay = 0;
	
	for(int i = 0; i < 3; i++)
	{
		m_aPriorityBroadcasts[i].m_Active = false;
		m_aPriorityBroadcasts[i].m_EndTick = 0;
		m_aPriorityBroadcasts[i].m_aText[0] = '\0';
		
	}
	m_JumpGrenadeCount=0;
	m_PriorityBroadcastCleared = true;//LineBroadcast
	m_LastZombiePos = vec2(0, 0);  
	m_LastZombieMoveTime = Server()->Tick();
	m_ZombieJumpPressed = false;  
    m_ZombieLastJumpTick = 0;  
	mem_zero(&m_ZombieLatestInput, sizeof(m_ZombieLatestInput));  
	mem_zero(&m_ZombieLatestPrevInput, sizeof(m_ZombieLatestPrevInput));
	m_TryingDirectionSmart = 0;
	Reset();
	GameServer()->Antibot()->OnPlayerInit(m_ClientId);
}

CPlayer::~CPlayer()
{
	GameServer()->Antibot()->OnPlayerDestroy(m_ClientId);
	delete m_pLastTarget;
	delete m_pCharacter;
	m_pCharacter = nullptr;
}

void CPlayer::Reset()
{
	m_DieTick = Server()->Tick();
	m_PreviousDieTick = m_DieTick;
	m_JoinTick = Server()->Tick();
	m_LastGeneratorFireTick = 0;
	delete m_pCharacter;
	m_pCharacter = nullptr;
	m_SpectatorId = SPEC_FREEVIEW;
	m_LastActionTick = Server()->Tick();
	m_TeamChangeTick = Server()->Tick();
	m_LastSetTeam = 0;
	m_LastInvited = 0;
	m_WeakHookSpawn = false;
	m_ZombieJumpPressed = false;  
    m_ZombieLastJumpTick = 0;  
	m_LastBotEmoteTick = 0;  
	m_NextBotEmoteDelay = 0;

	int *pIdMap = Server()->GetIdMap(m_ClientId);
	for(int i = 1; i < VANILLA_MAX_CLIENTS; i++)
	{
		pIdMap[i] = -1;
	}
	pIdMap[0] = m_ClientId;

	// DDRace

	m_LastCommandPos = 0;
	m_LastPlaytime = 0;
	m_ChatScore = 0;
	m_Moderating = false;
	m_EyeEmoteEnabled = true;
	if(Server()->IsSixup(m_ClientId))
		m_TimerType = TIMERTYPE_SIXUP;
	else
		m_TimerType = (g_Config.m_SvDefaultTimerType == TIMERTYPE_GAMETIMER || g_Config.m_SvDefaultTimerType == TIMERTYPE_GAMETIMER_AND_BROADCAST) ? TIMERTYPE_BROADCAST : g_Config.m_SvDefaultTimerType;

	m_DefEmote = EMOTE_NORMAL;
	m_Afk = true;
	m_LastWhisperTo = -1;
	m_LastSetSpectatorMode = 0;
	m_aTimeoutCode[0] = '\0';
	delete m_pLastTarget;
	m_pLastTarget = new CNetObj_PlayerInput({0});
	m_LastTargetInit = false;
	m_TuneZone = 0;
	m_TuneZoneOld = m_TuneZone;
	m_Halloween = false;
	m_FirstPacket = true;

	m_SendVoteIndex = -1;

	if(g_Config.m_Events)
	{
		const ETimeSeason Season = time_season();
		if(Season == SEASON_NEWYEAR)
		{
			m_DefEmote = EMOTE_HAPPY;
		}
		else if(Season == SEASON_HALLOWEEN)
		{
			m_DefEmote = EMOTE_ANGRY;
			m_Halloween = true;
		}
		else
		{
			m_DefEmote = EMOTE_NORMAL;
		}
	}
	m_OverrideEmoteReset = -1;

	GameServer()->Score()->PlayerData(m_ClientId)->Reset();

	m_Last_KickVote = 0;
	m_LastDDRaceTeamChange = 0;
	m_ShowOthers = g_Config.m_SvShowOthersDefault;
	m_ShowAll = g_Config.m_SvShowAllDefault;
	m_ShowDistance = vec2(1200, 800);
	m_SpecTeam = false;
	m_NinjaJetpack = false;

	m_Paused = PAUSE_NONE;
	m_DND = false;
	m_Whispers = true;

	m_LastPause = 0;
	m_Score.reset();

	// Variable initialized:
	m_LastSqlQuery = 0;
	m_ScoreQueryResult = nullptr;
	m_ScoreFinishResult = nullptr;

	int64_t Now = Server()->Tick();
	int64_t TickSpeed = Server()->TickSpeed();
	// If the player joins within ten seconds of the server becoming
	// non-empty, allow them to vote immediately. This allows players to
	// vote after map changes or when they join an empty server.
	//
	// Otherwise, block voting in the beginning after joining.
	if(Now > GameServer()->m_NonEmptySince + 10 * TickSpeed)
		m_FirstVoteTick = Now + g_Config.m_SvJoinVoteDelay * TickSpeed;
	else
		m_FirstVoteTick = Now;

	m_NotEligibleForFinish = false;
	m_EligibleForFinishCheck = 0;
	m_VotedForPractice = false;
	m_SwapTargetsClientId = -1;
	m_BirthdayAnnounced = false;
	m_RescueMode = RESCUEMODE_AUTO;

	m_CameraInfo.Reset();

	GameServer()->m_pController->InitPlayer(this); // ddnet-insta
}

static int PlayerFlags_SixToSeven(int Flags)
{
	int Seven = 0;
	if(Flags & PLAYERFLAG_CHATTING)
		Seven |= protocol7::PLAYERFLAG_CHATTING;
	if(Flags & PLAYERFLAG_SCOREBOARD)
		Seven |= protocol7::PLAYERFLAG_SCOREBOARD;

	return Seven;
}

void CPlayer::Tick()
{
	if(m_ScoreQueryResult != nullptr && m_ScoreQueryResult->m_Completed && m_SentSnaps >= 3)
	{
		ProcessScoreResult(*m_ScoreQueryResult);
		m_ScoreQueryResult = nullptr;
	}
	if(m_ScoreFinishResult != nullptr && m_ScoreFinishResult->m_Completed)
	{
		ProcessScoreResult(*m_ScoreFinishResult);
		m_ScoreFinishResult = nullptr;
	}

	if(!Server()->ClientIngame(m_ClientId))
		return;

	if(m_ChatScore > 0)
		m_ChatScore--;

	Server()->SetClientScore(m_ClientId, m_Score);

	if(m_Moderating && m_Afk)
	{
		m_Moderating = false;
		GameServer()->SendChatTarget(m_ClientId, "Active moderator mode disabled because you are afk.");

		if(!GameServer()->PlayerModerating())
			GameServer()->SendChat(-1, TEAM_ALL, "Server kick/spec votes are no longer actively moderated.");
	}

	// do latency stuff
	{
		IServer::CClientInfo Info;
		if(Server()->GetClientInfo(m_ClientId, &Info))
		{
			m_Latency.m_Accum += Info.m_Latency;
			m_Latency.m_AccumMax = maximum(m_Latency.m_AccumMax, Info.m_Latency);
			m_Latency.m_AccumMin = minimum(m_Latency.m_AccumMin, Info.m_Latency);
		}
		// each second
		if(Server()->Tick() % Server()->TickSpeed() == 0)
		{
			m_Latency.m_Avg = m_Latency.m_Accum / Server()->TickSpeed();
			m_Latency.m_Max = m_Latency.m_AccumMax;
			m_Latency.m_Min = m_Latency.m_AccumMin;
			m_Latency.m_Accum = 0;
			m_Latency.m_AccumMin = 1000;
			m_Latency.m_AccumMax = 0;
		}
	}

	if(Server()->GetNetErrorString(m_ClientId)[0])
	{
		SetInitialAfk(true);

		char aBuf[512];
		str_format(aBuf, sizeof(aBuf), "'%s' would have timed out, but can use timeout protection now", Server()->ClientName(m_ClientId));
		GameServer()->SendChat(-1, TEAM_ALL, aBuf);
		Server()->ResetNetErrorString(m_ClientId);
	}

	if(!GameServer()->m_World.m_Paused)
	{
		if(!m_pCharacter && m_DieTick + Server()->TickSpeed() * 3 <= Server()->Tick())
			Respawn();

		if(m_pCharacter)
		{
			if(m_pCharacter->IsAlive())
			{
				ProcessPause();
				if(!m_Paused)
					m_ViewPos = m_pCharacter->m_Pos;
			}
			else if(!m_pCharacter->IsPaused())
			{
				delete m_pCharacter;
				m_pCharacter = nullptr;
			}
		}
		else if(m_Spawning && !m_WeakHookSpawn && m_RespawnTick <= Server()->Tick())
			TryRespawn();
	}
	else
	{
		++m_RespawnTick;
		++m_DieTick;
		++m_PreviousDieTick;
		++m_JoinTick;
		++m_LastActionTick;
		++m_TeamChangeTick;
	}

	m_TuneZoneOld = m_TuneZone; // determine needed tunings with viewpos
	int CurrentIndex = GameServer()->Collision()->GetMapIndex(m_ViewPos);
	m_TuneZone = GameServer()->Collision()->IsTune(CurrentIndex);

	if(m_TuneZone != m_TuneZoneOld) // don't send tunings all the time
	{
		GameServer()->SendTuningParams(m_ClientId, m_TuneZone);
	}

	if(m_OverrideEmoteReset >= 0 && m_OverrideEmoteReset <= Server()->Tick())
	{
		m_OverrideEmoteReset = -1;
	}

	if(m_Halloween && m_pCharacter && !m_pCharacter->IsPaused())
	{
		if(1200 - ((Server()->Tick() - m_pCharacter->GetLastAction()) % (1200)) < 5)
		{
			GameServer()->SendEmoticon(GetCid(), EMOTICON_GHOST, -1);
		}
	}
}

void CPlayer::PostTick()
{
	// update latency value
	if(m_PlayerFlags & PLAYERFLAG_IN_MENU)
		m_aCurLatency[m_ClientId] = GameServer()->m_apPlayers[m_ClientId]->m_Latency.m_Min;

	if(m_PlayerFlags & PLAYERFLAG_SCOREBOARD)
	{
		for(int i = 0; i < MAX_CLIENTS; ++i)
		{
			if(GameServer()->m_apPlayers[i] && GameServer()->m_apPlayers[i]->GetTeam() != TEAM_SPECTATORS)
				m_aCurLatency[i] = GameServer()->m_apPlayers[i]->m_Latency.m_Min;
		}
	}

	// update view pos for spectators
	if((m_Team == TEAM_SPECTATORS || m_Paused) && m_SpectatorId != SPEC_FREEVIEW && GameServer()->m_apPlayers[m_SpectatorId] && GameServer()->m_apPlayers[m_SpectatorId]->GetCharacter())
		m_ViewPos = GameServer()->m_apPlayers[m_SpectatorId]->GetCharacter()->m_Pos;
}

void CPlayer::PostPostTick()
{
	if(!Server()->ClientIngame(m_ClientId))
		return;

	if(!GameServer()->m_World.m_Paused && !m_pCharacter && m_Spawning && m_WeakHookSpawn)
		TryRespawn();
}

void CPlayer::Snap(int SnappingClient)
{
	if(!Server()->ClientIngame(m_ClientId))
		return;

	int id = m_ClientId;
	if(!Server()->Translate(id, SnappingClient))
		return;

	CNetObj_ClientInfo *pClientInfo = Server()->SnapNewItem<CNetObj_ClientInfo>(id);
	if(!pClientInfo)
		return;

	StrToInts(&pClientInfo->m_Name0, 4, Server()->ClientName(m_ClientId));
	StrToInts(&pClientInfo->m_Clan0, 3, Server()->ClientClan(m_ClientId));
	pClientInfo->m_Country = Server()->ClientCountry(m_ClientId);
	StrToInts(&pClientInfo->m_Skin0, 6, m_TeeInfos.m_aSkinName);
	pClientInfo->m_UseCustomColor = m_TeeInfos.m_UseCustomColor;
	pClientInfo->m_ColorBody = m_TeeInfos.m_ColorBody;
	pClientInfo->m_ColorFeet = m_TeeInfos.m_ColorFeet;

	int SnappingClientVersion = GameServer()->GetClientVersion(SnappingClient);
	int Latency = SnappingClient == SERVER_DEMO_CLIENT ? m_Latency.m_Min : GameServer()->m_apPlayers[SnappingClient]->m_aCurLatency[m_ClientId];

	int Score;
	// This is the time sent to the player while ingame (do not confuse to the one reported to the master server).
	// Due to clients expecting this as a negative value, we have to make sure it's negative.
	// Special numbers:
	// -9999: means no time and isn't displayed in the scoreboard.
	if(m_Score.has_value())
	{
		// shift the time by a second if the player actually took 9999
		// seconds to finish the map.
		if(m_Score.value() == 9999)
			Score = -10000;
		else
			Score = -m_Score.value();
	}
	else
	{
		Score = -9999;
	}

	// send 0 if times of others are not shown
	if(SnappingClient != m_ClientId && g_Config.m_SvHideScore)
		Score = -9999;

	Score = GameServer()->m_pController->SnapPlayerScore(SnappingClient, this, Score); // ddnet-insta

	if(!Server()->IsSixup(SnappingClient))
	{
		CNetObj_PlayerInfo *pPlayerInfo = Server()->SnapNewItem<CNetObj_PlayerInfo>(id);
		if(!pPlayerInfo)
			return;

		pPlayerInfo->m_Latency = Latency;
		pPlayerInfo->m_Score = Score;
		pPlayerInfo->m_Local = (int)(m_ClientId == SnappingClient && (m_Paused != PAUSE_PAUSED || SnappingClientVersion >= VERSION_DDNET_OLD));
		pPlayerInfo->m_ClientId = id;
		pPlayerInfo->m_Team = m_Team;
		if(SnappingClientVersion < VERSION_DDNET_INDEPENDENT_SPECTATORS_TEAM)
		{
			// In older versions the SPECTATORS TEAM was also used if the own player is in PAUSE_PAUSED or if any player is in PAUSE_SPEC.
			pPlayerInfo->m_Team = (m_Paused != PAUSE_PAUSED || m_ClientId != SnappingClient) && m_Paused < PAUSE_SPEC ? m_Team : TEAM_SPECTATORS;
		}

		// ddnet-insta
		GameServer()->m_pController->SnapPlayer6(SnappingClient, this, pClientInfo, pPlayerInfo);
	}
	else
	{
		protocol7::CNetObj_PlayerInfo *pPlayerInfo = Server()->SnapNewItem<protocol7::CNetObj_PlayerInfo>(id);
		if(!pPlayerInfo)
			return;

		pPlayerInfo->m_PlayerFlags = PlayerFlags_SixToSeven(m_PlayerFlags);
		if(SnappingClientVersion >= VERSION_DDRACE && (m_PlayerFlags & PLAYERFLAG_AIM))
			pPlayerInfo->m_PlayerFlags |= protocol7::PLAYERFLAG_AIM;
		if(Server()->GetAuthedState(m_ClientId) && ((SnappingClient >= 0 && Server()->GetAuthedState(SnappingClient)) || !Server()->HasAuthHidden(m_ClientId)))
			pPlayerInfo->m_PlayerFlags |= protocol7::PLAYERFLAG_ADMIN;
		if(!GameServer()->m_pController->IsPlayerReadyMode() || m_IsReadyToPlay)
			pPlayerInfo->m_PlayerFlags |= protocol7::PLAYERFLAG_READY;

		// Times are in milliseconds for 0.7
		pPlayerInfo->m_Score = Score; // ddnet-insta moved milliseconds code to SnapPlayerScore()
		pPlayerInfo->m_Latency = Latency;

		// ddnet-insta
		pPlayerInfo->m_PlayerFlags = GameServer()->m_pController->SnapPlayerFlags7(SnappingClient, this, pPlayerInfo->m_PlayerFlags);
	}

	if(m_ClientId == SnappingClient && (m_Team == TEAM_SPECTATORS || m_Paused))
	{
		if(!Server()->IsSixup(SnappingClient))
		{
			CNetObj_SpectatorInfo *pSpectatorInfo = Server()->SnapNewItem<CNetObj_SpectatorInfo>(m_ClientId);
			if(!pSpectatorInfo)
				return;

			pSpectatorInfo->m_SpectatorId = m_SpectatorId;
			pSpectatorInfo->m_X = m_ViewPos.x;
			pSpectatorInfo->m_Y = m_ViewPos.y;
		}
		else
		{
			protocol7::CNetObj_SpectatorInfo *pSpectatorInfo = Server()->SnapNewItem<protocol7::CNetObj_SpectatorInfo>(m_ClientId);
			if(!pSpectatorInfo)
				return;

			pSpectatorInfo->m_SpecMode = m_SpectatorId == SPEC_FREEVIEW ? protocol7::SPEC_FREEVIEW : protocol7::SPEC_PLAYER;
			pSpectatorInfo->m_SpectatorId = m_SpectatorId;
			pSpectatorInfo->m_X = m_ViewPos.x;
			pSpectatorInfo->m_Y = m_ViewPos.y;
		}
	}

	if(m_ClientId == SnappingClient)
	{
		// send extended spectator info even when playing, this allows demo to record camera settings for local player
		const int SpectatingClient = ((m_Team != TEAM_SPECTATORS && !m_Paused) || m_SpectatorId < 0 || m_SpectatorId >= MAX_CLIENTS) ? id : m_SpectatorId;
		const CPlayer *pSpecPlayer = GameServer()->m_apPlayers[SpectatingClient];

		if(pSpecPlayer)
		{
			CNetObj_DDNetSpectatorInfo *pDDNetSpectatorInfo = Server()->SnapNewItem<CNetObj_DDNetSpectatorInfo>(id);
			if(!pDDNetSpectatorInfo)
				return;

			pDDNetSpectatorInfo->m_HasCameraInfo = pSpecPlayer->m_CameraInfo.m_HasCameraInfo;
			pDDNetSpectatorInfo->m_Zoom = pSpecPlayer->m_CameraInfo.m_Zoom * 1000.0f;
			pDDNetSpectatorInfo->m_Deadzone = pSpecPlayer->m_CameraInfo.m_Deadzone;
			pDDNetSpectatorInfo->m_FollowFactor = pSpecPlayer->m_CameraInfo.m_FollowFactor;

			if(SpectatingClient == id && SnappingClient != SERVER_DEMO_CLIENT && m_Team != TEAM_SPECTATORS && !m_Paused)
			{
				int SpectatorCount = 0;
				for(auto &pPlayer : GameServer()->m_apPlayers)
				{
					if(!pPlayer || pPlayer->m_ClientId == id || pPlayer->m_Afk ||
						(Server()->GetAuthedState(pPlayer->m_ClientId) && Server()->HasAuthHidden(pPlayer->m_ClientId)) ||
						!(pPlayer->m_Paused || pPlayer->m_Team == TEAM_SPECTATORS))
					{
						continue;
					}

					if(pPlayer->m_SpectatorId == id)
					{
						SpectatorCount++;
					}
					else if(GameServer()->m_apPlayers[id]->GetCharacter())
					{
						vec2 CheckPos = GameServer()->m_apPlayers[id]->GetCharacter()->GetPos();
						float dx = pPlayer->m_ViewPos.x - CheckPos.x;
						float dy = pPlayer->m_ViewPos.y - CheckPos.y;
						if(absolute(dx) < (pPlayer->m_ShowDistance.x / 2.5f) && absolute(dy) < (pPlayer->m_ShowDistance.y / 2.3f))
							SpectatorCount++;
					}
				}
				pDDNetSpectatorInfo->m_SpectatorCount = SpectatorCount;
			}
		}
	}

	CNetObj_DDNetPlayer *pDDNetPlayer = Server()->SnapNewItem<CNetObj_DDNetPlayer>(id);
	if(!pDDNetPlayer)
		return;

	if((SnappingClient >= 0 && Server()->GetAuthedState(SnappingClient)) || !Server()->HasAuthHidden(m_ClientId))
		pDDNetPlayer->m_AuthLevel = Server()->GetAuthedState(m_ClientId);
	else
		pDDNetPlayer->m_AuthLevel = AUTHED_NO;

	pDDNetPlayer->m_Flags = 0;
	if(m_Afk)
		pDDNetPlayer->m_Flags |= EXPLAYERFLAG_AFK;
	if(m_Paused == PAUSE_SPEC)
		pDDNetPlayer->m_Flags |= EXPLAYERFLAG_SPEC;
	if(m_Paused == PAUSE_PAUSED)
		pDDNetPlayer->m_Flags |= EXPLAYERFLAG_PAUSED;

	if(Server()->IsSixup(SnappingClient) && m_pCharacter && m_pCharacter->m_DDRaceState == ERaceState::STARTED &&
		GameServer()->m_apPlayers[SnappingClient]->m_TimerType == TIMERTYPE_SIXUP)
	{
		protocol7::CNetObj_PlayerInfoRace *pRaceInfo = Server()->SnapNewItem<protocol7::CNetObj_PlayerInfoRace>(id);
		if(!pRaceInfo)
			return;
		pRaceInfo->m_RaceStartTick = m_pCharacter->m_StartTime;
	}

	bool ShowSpec = m_pCharacter && m_pCharacter->IsPaused() && m_pCharacter->CanSnapCharacter(SnappingClient);

	if(SnappingClient != SERVER_DEMO_CLIENT)
	{
		CPlayer *pSnapPlayer = GameServer()->m_apPlayers[SnappingClient];
		ShowSpec = ShowSpec && (GameServer()->GetDDRaceTeam(m_ClientId) == GameServer()->GetDDRaceTeam(SnappingClient) || pSnapPlayer->m_ShowOthers == SHOW_OTHERS_ON || (pSnapPlayer->GetTeam() == TEAM_SPECTATORS || pSnapPlayer->IsPaused()));
	}

	if(ShowSpec)
	{
		CNetObj_SpecChar *pSpecChar = Server()->SnapNewItem<CNetObj_SpecChar>(id);
		if(!pSpecChar)
			return;

		pSpecChar->m_X = m_pCharacter->Core()->m_Pos.x;
		pSpecChar->m_Y = m_pCharacter->Core()->m_Pos.y;
	}

	// ddnet-insta
	GameServer()->m_pController->SnapDDNetPlayer(SnappingClient, this, pDDNetPlayer);
}

void CPlayer::FakeSnap()
{
	m_SentSnaps++;
	if(GetClientVersion() >= VERSION_DDNET_OLD)
		return;

	if(Server()->IsSixup(m_ClientId))
		return;

	int FakeId = VANILLA_MAX_CLIENTS - 1;

	CNetObj_ClientInfo *pClientInfo = Server()->SnapNewItem<CNetObj_ClientInfo>(FakeId);

	if(!pClientInfo)
		return;

	StrToInts(&pClientInfo->m_Name0, 4, " ");
	StrToInts(&pClientInfo->m_Clan0, 3, "");
	StrToInts(&pClientInfo->m_Skin0, 6, "default");

	if(m_Paused != PAUSE_PAUSED)
		return;

	CNetObj_PlayerInfo *pPlayerInfo = Server()->SnapNewItem<CNetObj_PlayerInfo>(FakeId);
	if(!pPlayerInfo)
		return;

	pPlayerInfo->m_Latency = m_Latency.m_Min;
	pPlayerInfo->m_Local = 1;
	pPlayerInfo->m_ClientId = FakeId;
	pPlayerInfo->m_Score = -9999;
	pPlayerInfo->m_Team = TEAM_SPECTATORS;

	CNetObj_SpectatorInfo *pSpectatorInfo = Server()->SnapNewItem<CNetObj_SpectatorInfo>(FakeId);
	if(!pSpectatorInfo)
		return;

	pSpectatorInfo->m_SpectatorId = m_SpectatorId;
	pSpectatorInfo->m_X = m_ViewPos.x;
	pSpectatorInfo->m_Y = m_ViewPos.y;
}

void CPlayer::OnDisconnect()
{
	KillCharacter();

	m_Moderating = false;
}

void CPlayer::OnPredictedInput(CNetObj_PlayerInput *pNewInput)
{
	// skip the input if chat is active
	if((m_PlayerFlags & PLAYERFLAG_CHATTING) && (pNewInput->m_PlayerFlags & PLAYERFLAG_CHATTING))
		return;

	AfkTimer();

	m_NumInputs++;

	if(m_pCharacter && !m_Paused && !(pNewInput->m_PlayerFlags & PLAYERFLAG_SPEC_CAM))
		m_pCharacter->OnPredictedInput(pNewInput);

	// Magic number when we can hope that client has successfully identified itself
	if(m_NumInputs == 20 && g_Config.m_SvClientSuggestion[0] != '\0' && GetClientVersion() <= VERSION_DDNET_OLD)
		GameServer()->SendBroadcast(g_Config.m_SvClientSuggestion, m_ClientId);
}

void CPlayer::OnDirectInput(CNetObj_PlayerInput *pNewInput)
{
	Server()->SetClientFlags(m_ClientId, pNewInput->m_PlayerFlags);

	AfkTimer();

	if(((pNewInput->m_PlayerFlags & PLAYERFLAG_SPEC_CAM) || GetClientVersion() < VERSION_DDNET_PLAYERFLAG_SPEC_CAM) && ((!m_pCharacter && m_Team == TEAM_SPECTATORS) || m_Paused) && m_SpectatorId == SPEC_FREEVIEW)
		m_ViewPos = vec2(pNewInput->m_TargetX, pNewInput->m_TargetY);

	// check for activity
	// if a player is killed, their scoreboard opens automatically, so ignore that flag
	CNetObj_PlayerInput NewWithoutScoreboard = *pNewInput;
	CNetObj_PlayerInput LastWithoutScoreboard = *m_pLastTarget;
	NewWithoutScoreboard.m_PlayerFlags &= ~PLAYERFLAG_SCOREBOARD;
	LastWithoutScoreboard.m_PlayerFlags &= ~PLAYERFLAG_SCOREBOARD;
	if(mem_comp(&NewWithoutScoreboard, &LastWithoutScoreboard, sizeof(CNetObj_PlayerInput)))
	{
		mem_copy(m_pLastTarget, pNewInput, sizeof(CNetObj_PlayerInput));
		// Ignore the first direct input and keep the player afk as it is sent automatically
		if(m_LastTargetInit)
			UpdatePlaytime();
		m_LastActionTick = Server()->Tick();
		m_LastTargetInit = true;
	}
}

void CPlayer::OnPredictedEarlyInput(CNetObj_PlayerInput *pNewInput)
{
	m_PlayerFlags = pNewInput->m_PlayerFlags;

	if(!m_pCharacter && m_Team != TEAM_SPECTATORS && (pNewInput->m_Fire & 1))
		m_Spawning = true;

	// skip the input if chat is active
	if(m_PlayerFlags & PLAYERFLAG_CHATTING)
		return;

	if(m_pCharacter && !m_Paused && !(m_PlayerFlags & PLAYERFLAG_SPEC_CAM))
		m_pCharacter->OnDirectInput(pNewInput);
}

int CPlayer::GetClientVersion() const
{
	return m_pGameServer->GetClientVersion(m_ClientId);
}

CCharacter *CPlayer::GetCharacter()
{
	if(m_pCharacter && m_pCharacter->IsAlive())
		return m_pCharacter;
	return nullptr;
}

const CCharacter *CPlayer::GetCharacter() const
{
	if(m_pCharacter && m_pCharacter->IsAlive())
		return m_pCharacter;
	return nullptr;
}

void CPlayer::KillCharacter(int Weapon, bool SendKillMsg)
{
	if(m_pCharacter)
	{
		m_pCharacter->Die(m_ClientId, Weapon, SendKillMsg);

		delete m_pCharacter;
		m_pCharacter = nullptr;
	}
}

void CPlayer::Respawn(bool WeakHook)
{
	if(m_Team != TEAM_SPECTATORS)
	{
		m_WeakHookSpawn = WeakHook;
		m_Spawning = true;

		// ddnet-insta
		if(m_IsDead)
		{
			m_DeadSpecMode = true;
			m_Spawning = false;
		}
		else
		{
			m_IsReadyToPlay = true;
		}
		return;
	}

	m_DeadSpecMode = false;
}

CCharacter *CPlayer::ForceSpawn(vec2 Pos)
{
	m_Spawning = false;
	m_pCharacter = new(m_ClientId) CCharacter(&GameServer()->m_World, GameServer()->GetLastPlayerInput(m_ClientId));
	m_pCharacter->Spawn(this, Pos);
	m_Team = 0;
	return m_pCharacter;
}

void CPlayer::SetTeam(int Team, bool DoChatMsg)
{
	KillCharacter();

	m_Team = Team;
	m_LastSetTeam = Server()->Tick();
	m_LastActionTick = Server()->Tick();
	m_SpectatorId = SPEC_FREEVIEW;

	protocol7::CNetMsg_Sv_Team Msg;
	Msg.m_ClientId = m_ClientId;
	Msg.m_Team = m_Team;
	Msg.m_Silent = !DoChatMsg;
	Msg.m_CooldownTick = m_LastSetTeam + Server()->TickSpeed() * g_Config.m_SvTeamChangeDelay;
	Server()->SendPackMsg(&Msg, MSGFLAG_VITAL | MSGFLAG_NORECORD, -1);

	// we got to wait 0.5 secs before respawning
	m_RespawnTick = Server()->Tick() + Server()->TickSpeed() / 2;

	if(Team == TEAM_SPECTATORS)
	{
		// update spectator modes
		for(auto &pPlayer : GameServer()->m_apPlayers)
		{
			if(pPlayer && pPlayer->m_SpectatorId == m_ClientId)
				pPlayer->m_SpectatorId = SPEC_FREEVIEW;
		}
	}

	Server()->ExpireServerInfo();
}

bool CPlayer::SetTimerType(int TimerType)
{
	if(TimerType == TIMERTYPE_DEFAULT)
	{
		if(Server()->IsSixup(m_ClientId))
			m_TimerType = TIMERTYPE_SIXUP;
		else
			SetTimerType(g_Config.m_SvDefaultTimerType);

		return true;
	}

	if(Server()->IsSixup(m_ClientId))
	{
		if(TimerType == TIMERTYPE_SIXUP || TimerType == TIMERTYPE_NONE)
		{
			m_TimerType = TimerType;
			return true;
		}
		else
			return false;
	}

	if(TimerType == TIMERTYPE_GAMETIMER)
	{
		if(GetClientVersion() >= VERSION_DDNET_GAMETICK)
			m_TimerType = TimerType;
		else
			return false;
	}
	else if(TimerType == TIMERTYPE_GAMETIMER_AND_BROADCAST)
	{
		if(GetClientVersion() >= VERSION_DDNET_GAMETICK)
			m_TimerType = TimerType;
		else
		{
			m_TimerType = TIMERTYPE_BROADCAST;
			return false;
		}
	}
	else
		m_TimerType = TimerType;

	return true;
}

void CPlayer::TryRespawn()
{
	vec2 SpawnPos;
	CGameControllerBausur* pBausurController = static_cast<CGameControllerBausur*>(GameServer()->m_pController);  
    pBausurController->m_CurrentSpawningClientId = m_ClientId;  

    if(!GameServer()->m_pController->CanSpawn(m_Team, &SpawnPos, GameServer()->GetDDRaceTeam(m_ClientId)))  
    {  
        pBausurController->m_CurrentSpawningClientId = -1;  
        return;  
    }  
      
    // 重置  
    pBausurController->m_CurrentSpawningClientId = -1;  

	m_WeakHookSpawn = false;
	m_Spawning = false;
	m_pCharacter = new(m_ClientId) CCharacter(&GameServer()->m_World, GameServer()->GetLastPlayerInput(m_ClientId));
	m_ViewPos = SpawnPos;
	m_pCharacter->Spawn(this, SpawnPos);
	GameServer()->CreatePlayerSpawn(SpawnPos, GameServer()->m_pController->GetMaskForPlayerWorldEvent(m_ClientId));

	if(g_Config.m_SvTeam == SV_TEAM_FORCED_SOLO)
		m_pCharacter->SetSolo(true);
}

void CPlayer::UpdatePlaytime()
{
	m_LastPlaytime = time_get();
}

void CPlayer::AfkTimer()
{
	SetAfk(g_Config.m_SvMaxAfkTime != 0 && m_LastPlaytime < time_get() - time_freq() * g_Config.m_SvMaxAfkTime);
}

void CPlayer::SetAfk(bool Afk)
{
	if(m_Afk != Afk)
	{
		Server()->ExpireServerInfo();
		m_Afk = Afk;
	}
}

void CPlayer::SetInitialAfk(bool Afk)
{
	if(g_Config.m_SvMaxAfkTime == 0)
	{
		SetAfk(false);
		return;
	}

	SetAfk(Afk);

	// Ensure that the AFK state is not reset again automatically
	if(Afk)
		m_LastPlaytime = time_get() - time_freq() * g_Config.m_SvMaxAfkTime - 1;
	else
		m_LastPlaytime = time_get();
}

int CPlayer::GetDefaultEmote() const
{
	if(m_OverrideEmoteReset >= 0)
		return m_OverrideEmote;

	return m_DefEmote;
}

void CPlayer::OverrideDefaultEmote(int Emote, int Tick)
{
	m_OverrideEmote = Emote;
	m_OverrideEmoteReset = Tick;
	m_LastEyeEmote = Server()->Tick();
}

bool CPlayer::CanOverrideDefaultEmote() const
{
	return m_LastEyeEmote == 0 || m_LastEyeEmote + (int64_t)g_Config.m_SvEyeEmoteChangeDelay * Server()->TickSpeed() < Server()->Tick();
}

bool CPlayer::CanSpec() const
{
	return m_pCharacter->IsGrounded() && m_pCharacter->m_Pos == m_pCharacter->m_PrevPos;
}

void CPlayer::ProcessPause()
{
	if(m_ForcePauseTime && m_ForcePauseTime < Server()->Tick())
	{
		m_ForcePauseTime = 0;
		GameServer()->SendChatTarget(m_ClientId, "The force pause timer is now over, you can exit with /spec");
	}

	if(m_Paused == PAUSE_SPEC && !m_pCharacter->IsPaused() && CanSpec())
	{
		m_pCharacter->Pause(true);
		GameServer()->CreateDeath(m_pCharacter->m_Pos, m_ClientId, GameServer()->m_pController->GetMaskForPlayerWorldEvent(m_ClientId));
		GameServer()->CreateSound(m_pCharacter->m_Pos, SOUND_PLAYER_DIE, GameServer()->m_pController->GetMaskForPlayerWorldEvent(m_ClientId));
	}
}

int CPlayer::Pause(int State, bool Force)
{
	if(State < PAUSE_NONE || State > PAUSE_SPEC) // Invalid pause state passed
		return 0;

	if(!m_pCharacter)
		return 0;

	char aBuf[128];
	if(State != m_Paused)
	{
		// Get to wanted state
		switch(State)
		{
		case PAUSE_PAUSED:
		case PAUSE_NONE:
			if(m_pCharacter->IsPaused()) // First condition might be unnecessary
			{
				if(!Force && m_LastPause && m_LastPause + (int64_t)g_Config.m_SvSpecFrequency * Server()->TickSpeed() > Server()->Tick())
				{
					GameServer()->SendChatTarget(m_ClientId, "Can't /spec that quickly.");
					return m_Paused; // Do not update state. Do not collect $200
				}
				m_pCharacter->Pause(false);
				m_ViewPos = m_pCharacter->m_Pos;
				GameServer()->CreatePlayerSpawn(m_pCharacter->m_Pos, GameServer()->m_pController->GetMaskForPlayerWorldEvent(m_ClientId));
			}
			[[fallthrough]];
		case PAUSE_SPEC:
			if(g_Config.m_SvPauseMessages)
			{
				str_format(aBuf, sizeof(aBuf), (State > PAUSE_NONE) ? "'%s' speced" : "'%s' resumed", Server()->ClientName(m_ClientId));
				GameServer()->SendChat(-1, TEAM_ALL, aBuf);
			}
			break;
		}

		// Update state
		m_Paused = State;
		m_LastPause = Server()->Tick();

		// Sixup needs a teamchange
		protocol7::CNetMsg_Sv_Team Msg;
		Msg.m_ClientId = m_ClientId;
		Msg.m_CooldownTick = Server()->Tick();
		Msg.m_Silent = true;
		Msg.m_Team = m_Paused ? protocol7::TEAM_SPECTATORS : m_Team;

		GameServer()->Server()->SendPackMsg(&Msg, MSGFLAG_VITAL | MSGFLAG_NORECORD, m_ClientId);
	}

	return m_Paused;
}

int CPlayer::ForcePause(int Time)
{
	m_ForcePauseTime = Server()->Tick() + Server()->TickSpeed() * Time;

	if(g_Config.m_SvPauseMessages)
	{
		char aBuf[128];
		str_format(aBuf, sizeof(aBuf), "'%s' was force-paused for %ds", Server()->ClientName(m_ClientId), Time);
		GameServer()->SendChat(-1, TEAM_ALL, aBuf);
	}

	return Pause(PAUSE_SPEC, true);
}

int CPlayer::IsPaused() const
{
	return m_ForcePauseTime ? m_ForcePauseTime : -1 * m_Paused;
}

bool CPlayer::IsPlaying() const
{
	return m_pCharacter && m_pCharacter->IsAlive();
}

void CPlayer::SpectatePlayerName(const char *pName)
{
	if(!pName)
		return;

	for(int i = 0; i < MAX_CLIENTS; ++i)
	{
		if(i != m_ClientId && Server()->ClientIngame(i) && !str_comp(pName, Server()->ClientName(i)))
		{
			m_SpectatorId = i;
			return;
		}
	}
}

void CPlayer::ProcessScoreResult(CScorePlayerResult &Result)
{
	if(Result.m_Success) // SQL request was successful
	{
		switch(Result.m_MessageKind)
		{
		case CScorePlayerResult::DIRECT:
			for(auto &aMessage : Result.m_Data.m_aaMessages)
			{
				if(aMessage[0] == 0)
					break;
				GameServer()->SendChatTarget(m_ClientId, aMessage);
			}
			break;
		case CScorePlayerResult::ALL:
		{
			bool PrimaryMessage = true;
			for(auto &aMessage : Result.m_Data.m_aaMessages)
			{
				if(aMessage[0] == 0)
					break;

				if(GameServer()->ProcessSpamProtection(m_ClientId) && PrimaryMessage)
					break;

				GameServer()->SendChat(-1, TEAM_ALL, aMessage, -1);
				PrimaryMessage = false;
			}
			break;
		}
		case CScorePlayerResult::BROADCAST:
			if(Result.m_Data.m_aBroadcast[0] != 0)
				GameServer()->SendBroadcast(Result.m_Data.m_aBroadcast, -1);
			break;
		case CScorePlayerResult::MAP_VOTE:
			GameServer()->m_VoteType = CGameContext::VOTE_TYPE_OPTION;
			GameServer()->m_LastMapVote = time_get();

			char aCmd[256];
			str_format(aCmd, sizeof(aCmd),
				"sv_reset_file types/%s/flexreset.cfg; change_map \"%s\"",
				Result.m_Data.m_MapVote.m_aServer, Result.m_Data.m_MapVote.m_aMap);

			char aChatmsg[512];
			str_format(aChatmsg, sizeof(aChatmsg), "'%s' called vote to change server option '%s' (%s)",
				Server()->ClientName(m_ClientId), Result.m_Data.m_MapVote.m_aMap, "/map");

			GameServer()->CallVote(m_ClientId, Result.m_Data.m_MapVote.m_aMap, aCmd, "/map", aChatmsg);
			break;
		case CScorePlayerResult::PLAYER_INFO:
		{
			if(Result.m_Data.m_Info.m_Time.has_value())
			{
				GameServer()->Score()->PlayerData(m_ClientId)->Set(Result.m_Data.m_Info.m_Time.value(), Result.m_Data.m_Info.m_aTimeCp);
				GameServer()->m_pController->OnDDRaceTimeLoad(this, Result.m_Data.m_Info.m_Time.value()); // ddnet-insta
			}
			Server()->ExpireServerInfo();
			int Birthday = Result.m_Data.m_Info.m_Birthday;
			if(Birthday != 0 && !m_BirthdayAnnounced && GetCharacter())
			{
				char aBuf[512];
				str_format(aBuf, sizeof(aBuf),
					"Happy DDNet birthday to %s for finishing their first map %d year%s ago!",
					Server()->ClientName(m_ClientId), Birthday, Birthday > 1 ? "s" : "");
				GameServer()->SendChat(-1, TEAM_ALL, aBuf, m_ClientId);
				str_format(aBuf, sizeof(aBuf),
					"Happy DDNet birthday, %s!\nYou have finished your first map exactly %d year%s ago!",
					Server()->ClientName(m_ClientId), Birthday, Birthday > 1 ? "s" : "");
				GameServer()->SendBroadcast(aBuf, m_ClientId);
				m_BirthdayAnnounced = true;

				GameServer()->CreateBirthdayEffect(GetCharacter()->m_Pos, GetCharacter()->TeamMask());
			}
			GameServer()->SendRecord(m_ClientId);
			break;
		}
		case CScorePlayerResult::PLAYER_TIMECP:
			GameServer()->Score()->PlayerData(m_ClientId)->SetBestTimeCp(Result.m_Data.m_Info.m_aTimeCp);
			char aBuf[128], aTime[32];
			str_time_float(Result.m_Data.m_Info.m_Time.value(), TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
			str_format(aBuf, sizeof(aBuf), "Showing the checkpoint times for '%s' with a race time of %s", Result.m_Data.m_Info.m_aRequestedPlayer, aTime);
			GameServer()->SendChatTarget(m_ClientId, aBuf);
			break;
		}
	}
}

vec2 CPlayer::CCameraInfo::ConvertTargetToWorld(vec2 Position, vec2 Target) const
{
	vec2 TargetCameraOffset(0, 0);
	float l = length(Target);

	if(l > 0.0001f) // make sure that this isn't 0
	{
		float OffsetAmount = maximum(l - m_Deadzone, 0.0f) * (m_FollowFactor / 100.0f);
		TargetCameraOffset = normalize_pre_length(Target, l) * OffsetAmount;
	}

	return Position + (Target - TargetCameraOffset) * m_Zoom + TargetCameraOffset;
}

void CPlayer::CCameraInfo::Write(const CNetMsg_Cl_CameraInfo *Msg)
{
	m_HasCameraInfo = true;
	m_Zoom = Msg->m_Zoom / 1000.0f;
	m_Deadzone = Msg->m_Deadzone;
	m_FollowFactor = Msg->m_FollowFactor;
}

void CPlayer::CCameraInfo::Reset()
{
	m_HasCameraInfo = false;
	m_Zoom = 1.0f;
	m_Deadzone = 0.0f;
	m_FollowFactor = 0.0f;
}

void CPlayer::HandleZombieBot(CNetObj_PlayerInput &Input)
{
    if(!m_IsReadyToPlay)
        m_IsReadyToPlay = true;
    if(!GetCharacter())
        return;
    m_Afk = false;
    UpdatePlaytime();
    CCharacter *pChr = GetCharacter();
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;

    vec2 MyPos = pChr->GetPos();
    vec2 *m_pPos = &MyPos; // 为了兼容KZBot代码

    // 卡住检测逻辑
    float MovementThreshold = 32.0f; // 1格的距离
    if(distance(MyPos, m_LastZombiePos) > MovementThreshold)
    {
        // 位置有变化，更新记录
        m_LastZombiePos = MyPos;
        m_LastZombieMoveTime = Server()->Tick();
    }
    else
    {
        // 位置没有明显变化，检查是否卡住太久
        if(Server()->Tick() - m_LastZombieMoveTime > ZOMBIE_STUCK_TIME)
        {
            // 卡住太久，自杀重生
            pChr->Die(m_ClientId, WEAPON_SELF);
            return;
        }
    }

    // 清零所有输入
    Input.m_Hook = 0;
    Input.m_Fire = 0;
    Input.m_Jump = 0;
    Input.m_Direction = 0;

    // 首先检查30格范围内是否有人类
    const float HumanDetectionRange = 30 * 32.0f; // 30格 = 960像素
    CCharacter *pNearbyHuman = nullptr;
    float NearbyHumanDistance = HumanDetectionRange;

    for(int i = 0; i < MAX_CLIENTS; i++)
    {
        if(!GameServer()->m_apPlayers[i])
            continue;

        if(pController->IsHuman(i))
        {
            CCharacter *pHuman = GameServer()->m_apPlayers[i]->GetCharacter();
            if(pHuman && pHuman->IsAlive())
            {
                float Distance = distance(MyPos, pHuman->GetPos());
                if(Distance < NearbyHumanDistance)
                {
                    NearbyHumanDistance = Distance;
                    pNearbyHuman = pHuman;
                }
            }
        }
    }

    vec2 TargetPos;
    bool HasTarget = false;
    float TargetDistance = 0;

    if(pNearbyHuman)
    {
        // 优先攻击近距离人类
        TargetPos = pNearbyHuman->GetPos();
        TargetDistance = NearbyHumanDistance;
        HasTarget = true;
    }
    else
    {

        float ClosestBaseDistance = 999999.0f;

        int BaseCount = pController->GetBaseCount();
        for(int i = 0; i < BaseCount; i++)
        {
            // 关键修改：检查基地是否已被摧毁
            if(pController->IsGeneratorDestroyed(i))
            {
                continue; // 跳过已摧毁的基地
            }

            vec2 BasePos = pController->GetBasePosition(i);
            float Distance = distance(MyPos, BasePos);
            if(Distance < ClosestBaseDistance)
            {
                ClosestBaseDistance = Distance;
                TargetPos = BasePos;
                TargetDistance = Distance;
                HasTarget = true;
            }
        }
    }

    // 如果找到了目标，使用KZBot的智能移动逻辑
    if(HasTarget)
    {

        Input.m_TargetX = (int)(TargetPos.x - MyPos.x);
        Input.m_TargetY = (int)(TargetPos.y - MyPos.y);


        bool targetisup = false;
        bool dontjump = false;
        bool butjumpifwall = true;
        bool jumpifgoingtofall = false;


        if(((TargetPos.x - m_pPos->x < 0 ? (TargetPos.y - m_pPos->y < 0 ? TargetPos.x - m_pPos->x > TargetPos.y - m_pPos->y : (TargetPos.x - m_pPos->x)*-1 < TargetPos.y - m_pPos->y) : (TargetPos.y - m_pPos->y < 0 ? TargetPos.x - m_pPos->x < (TargetPos.y - m_pPos->y)*-1 : TargetPos.x - m_pPos->x < TargetPos.y - m_pPos->y)) && TargetPos.x > m_pPos->x - 500.0f && TargetPos.x < m_pPos->x + 500.0f))
        {
            // 目标在上方/下方
            bool left = false, right = false;

            if(TargetPos.y < m_pPos->y)
            {
                left = GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(-400.f,-400.f), nullptr, nullptr);
                right = GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(400.f,-400.f), nullptr, nullptr);

                if(left && right && !m_TryingDirectionSmart && !GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(0,-350.f), nullptr, nullptr))
                {
                    Input.m_Direction = TargetPos.x > m_pPos->x ? 1 : -1;
                    targetisup = true;
                }
                else if(!m_TryingDirectionSmart && !left)
                {
                    Input.m_Direction = -1;
                    targetisup = true;
                }
                else if(!m_TryingDirectionSmart && !right)
                {
                    Input.m_Direction = 1;
                    targetisup = true;
                }
                else
                {
                    if(!m_TryingDirectionSmart)
                    {
                        m_TryingDirectionSmart = TargetPos.x > m_pPos->x ? 1 : -1;
                    }
                    else
                    {
                        Input.m_Direction = m_TryingDirectionSmart;
                    }
                }
            }
            else
            {
                left = GameServer()->Collision()->IntersectLine(*m_pPos + vec2(-100.f,0), *m_pPos + vec2(-100.f,-100.f), nullptr, nullptr);
                right = GameServer()->Collision()->IntersectLine(*m_pPos + vec2(100.f,0), *m_pPos + vec2(100.f,-100.f), nullptr, nullptr);

                if(left && right && !m_TryingDirectionSmart && !GameServer()->Collision()->IntersectLine(*m_pPos + vec2(0,0), *m_pPos + vec2(0,-100.f), nullptr, nullptr))
                {
                    m_TryingDirectionSmart = TargetPos.x > m_pPos->x ? 1 : -1;
                }
                else if(!left && !m_TryingDirectionSmart)
                {
                    m_TryingDirectionSmart = -1;
                    dontjump = true;
                    butjumpifwall = true;
                }
                else if(!right && !m_TryingDirectionSmart)
                {
                    m_TryingDirectionSmart = 1;
                    dontjump = true;
                    butjumpifwall = true;
                }
                else
                {
                    bool leftside = false, rightside = false;
                    vec2 leftcol, rightcol;

                    if(!m_TryingDirectionSmart)
                    {
                        if(!(leftside = GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(-1000.f,0), nullptr, &leftcol)))
                        {
                            m_TryingDirectionSmart = -1;
                        }
                        else if(!(rightside = GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(1000.f,0), nullptr, &rightcol)))
                        {
                            m_TryingDirectionSmart = 1;
                        }
                        else
                        {
                            float d1, d2;
                            d1 = distance(*m_pPos, leftcol);
                            d2 = distance(*m_pPos, rightcol);

                            if(d1 > d2)
                            {
                                m_TryingDirectionSmart = 1;
                            }
                            else
                            {
                                m_TryingDirectionSmart = -1;
                            }
                        }
                    }
                    else
                    {
                        Input.m_Direction = m_TryingDirectionSmart;
                    }
                }
            }
        }
        else
        {
            // 目标还很远
            if(TargetPos.x > m_pPos->x)
            {
                if(!GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(100.f,0), nullptr, nullptr))
                {
                    Input.m_Direction = 1;
                    dontjump = true;
                    jumpifgoingtofall = true;
                    butjumpifwall = true;
                }
                else if(!(GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(50.f,50.f), nullptr, nullptr)) || !(GameServer()->Collision()->IntersectLine(*m_pPos + vec2(0,100.f), *m_pPos + vec2(50.f,150.f), nullptr, nullptr)))
                {
                    Input.m_Direction = 1;
                    jumpifgoingtofall = true;
                    dontjump = true;
                    butjumpifwall = true;
                }
                else if(!(GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(50.f,-50.f), nullptr, nullptr)) || !(GameServer()->Collision()->IntersectLine(*m_pPos + vec2(0,-100.f), *m_pPos + vec2(50.f,-150.f), nullptr, nullptr)))
                {
                    Input.m_Direction = 1;
                    targetisup = true;
                }
                else
                {
                    if(!m_TryingDirectionSmart)
                    {
                        bool upside = false, downside = false;
                        downside = GameServer()->Collision()->IntersectLine(*m_pPos + vec2(pChr->GetProximityRadius()/2,0), *m_pPos + vec2(0,300.f), nullptr, nullptr);
                        upside = GameServer()->Collision()->IntersectLine(*m_pPos + vec2(pChr->GetProximityRadius()/2,0), *m_pPos + vec2(0,-150.f), nullptr, nullptr);
                        if(!upside)
                        {
                            targetisup = true;
                        }
                        else if(downside)
                        {
                            m_TryingDirectionSmart = -1;
                            targetisup = true;
                        }
                    }
                }
            }
            else
            {
                if(!GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(-100.f,0), nullptr, nullptr))
                {
                    Input.m_Direction = -1;
                    jumpifgoingtofall = true;
                    dontjump = true;
                    butjumpifwall = true;
                }
                else if(!(GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(-50.f,100.f), nullptr, nullptr)) || !(GameServer()->Collision()->IntersectLine(*m_pPos + vec2(0,100.f), *m_pPos + vec2(-50.f,150.f), nullptr, nullptr)))
                {
                    Input.m_Direction = -1;
                    jumpifgoingtofall = true;
                    dontjump = true;
                    butjumpifwall = true;
                }
                else if(!(GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(-50.f,-100.f), nullptr, nullptr)) || !(GameServer()->Collision()->IntersectLine(*m_pPos + vec2(0,-100.f), *m_pPos + vec2(-50.f,-150.f), nullptr, nullptr)))
                {
                    Input.m_Direction = -1;
                    targetisup = true;
                }
                else
                {
                    if(!m_TryingDirectionSmart)
                    {
                        bool upside = false, downside = false;
                        downside = GameServer()->Collision()->IntersectLine(*m_pPos + vec2(pChr->GetProximityRadius()/-2,0), *m_pPos + vec2(0,300.f), nullptr, nullptr);
                        upside = GameServer()->Collision()->IntersectLine(*m_pPos + vec2(pChr->GetProximityRadius()/-2,0), *m_pPos + vec2(0,-150.f), nullptr, nullptr);
                        if(!upside)
                        {
                            targetisup = true;
                        }
                        else if(upside && downside)
                        {
                            m_TryingDirectionSmart = 1;
                            targetisup = true;
                        }
                    }
                }
            }
        }

        if(targetisup)
        {
            Input.m_Jump = 1;
        }
        else if(dontjump)
        {
            // 不跳跃，但如果遇到墙体且允许跳跃则跳跃
            if(butjumpifwall)
            {
                // 检测前方是否有墙体
                int Direction = Input.m_Direction;
                if(Direction != 0)
                {
                    vec2 CheckPos = *m_pPos + vec2(Direction * 50.0f, 0);
                    if(GameServer()->Collision()->IntersectLine(*m_pPos, CheckPos, nullptr, nullptr))
                    {
                        Input.m_Jump = 1;
                    }
                }
            }

            // 如果即将掉落且允许跳跃
            if(jumpifgoingtofall)
            {
                int Direction = Input.m_Direction;
                if(Direction != 0)
                {
                    vec2 FallCheckPos = *m_pPos + vec2(Direction * 64.0f, 64.0f);
                    if(!GameServer()->Collision()->IntersectLine(*m_pPos + vec2(Direction * 32.0f, 0), FallCheckPos, nullptr, nullptr))
                    {
                        Input.m_Jump = 1;
                    }
                }
            }
        }

        // 重置智能方向状态（当到达目标附近时）
        if(distance(*m_pPos, TargetPos) < 100.0f)
        {
            m_TryingDirectionSmart = 0;
        }

        // 僵尸只使用锤子武器
        Input.m_WantedWeapon = WEAPON_HAMMER + 1;

        // 锤子攻击范围内的攻击逻辑
        if(TargetDistance < 80.0f)
        {
            if(!m_LastZombieFire)
            {
                Input.m_Fire = 1;
                m_LastZombieFire = true;
            }
            else
            {
                Input.m_Fire = 0;
                m_LastZombieFire = false;
            }
        }

        // 改进的钩子逻辑 - 降低命中率
        if(TargetDistance < 300.0f && TargetDistance > 100.0f)
        {
            // 每0.5秒才尝试一次钩子，降低命中率
            if(Server()->Tick() % (Server()->TickSpeed() / 2) == 0)
            {
                // 添加碰撞检测，避免穿墙钩子
                if(!GameServer()->Collision()->IntersectLine(MyPos, TargetPos, nullptr, nullptr))
                {
                    Input.m_Hook = 1;
                }
            }
        }
    }
	// 定时发送随机表情  
	if(Server()->Tick() - m_LastBotEmoteTick >= m_NextBotEmoteDelay)  
	{  
		// 随机选择表情（0-15为有效表情范围）  
		int RandomEmoticon = rand() % 16;  
		
		// 发送表情消息  
		CNetMsg_Cl_Emoticon EmoteMsg;  
		EmoteMsg.m_Emoticon = RandomEmoticon;  
		GameServer()->OnEmoticonNetMessage(&EmoteMsg, m_ClientId);  
		
		// 更新计时器，设置下次表情时间（5-15秒随机间隔）  
		m_LastBotEmoteTick = Server()->Tick();  
		m_NextBotEmoteDelay = (5 + rand() % 11) * Server()->TickSpeed();  
	}

    // 设置玩家标志
    Input.m_PlayerFlags = PLAYERFLAG_PLAYING;
}

void CPlayer::HandleGeneratorBot(CNetObj_PlayerInput &Input)  
{  
    if(!m_IsReadyToPlay)  
        m_IsReadyToPlay = true;  
    if(!GetCharacter())  
        return;  
    UpdatePlaytime();
    CCharacter *pChr = GetCharacter();  
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
      
    // 基础输入设置  
    Input.m_Fire = 0;  
    Input.m_Direction = 0;  
    Input.m_Jump = 0;  
    Input.m_Hook = 0;  
    Input.m_TargetX = 0;  
    Input.m_TargetY = 0;  
      
    // 设置无敌状态和固定位置  
    if(!pChr->GetCore().m_Invincible)  
        pChr->SetInvincible(true);  
      
    // 固定发动机位置  
    int GeneratorIndex = pController->GetGeneratorIndexByClientId(GetCid());  
    if(GeneratorIndex >= 0)  
    {  
        vec2 BasePos = pController->GetBasePosition(GeneratorIndex);  
        pChr->SetPosition(BasePos);  
        pChr->ResetVelocity();  
          
        // 添加反击逻辑  
        HandleGeneratorCounterAttack(Input, pController, pChr);  
    }  
}  
  
void CPlayer::HandleGeneratorCounterAttack(CNetObj_PlayerInput &Input, CGameControllerBausur* pController, CCharacter* pChr)  
{  
    // 确保发动机有手枪  
    if(!pChr->GetCore().m_aWeapons[WEAPON_LASER].m_Got)    
    {    
        pChr->GiveWeapon(WEAPON_LASER, false, -1); // 无限弹药    
    }  
      
    // 检查射击冷却  
    static int s_LastFireTick = 0;  
    if(Server()->Tick() - m_LastGeneratorFireTick < Server()->TickSpeed() * 2)  
        return;   
      
    // 寻找最近的感染者  
    CCharacter *pClosestInfected = nullptr;  
    float ClosestDistance = 400.0f; // 反击范围  
    vec2 MyPos = pChr->GetPos();  
      
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(!GameServer()->m_apPlayers[i])  
            continue;  
              
        if(pController->IsInfected(i))// 只攻击真实感染者玩家  
        {  
            CCharacter *pInfected = GameServer()->m_apPlayers[i]->GetCharacter();  
            if(pInfected && pInfected->IsAlive())  
            {  
                float Distance = distance(MyPos, pInfected->GetPos());  
                if(Distance < ClosestDistance)  
                {  
                    ClosestDistance = Distance;  
                    pClosestInfected = pInfected;  
                }  
            }  
        }  
    }  
      
    // 如果找到目标，进行反击  
    if(pClosestInfected)    
    {    
        // 设置瞄准方向和切换武器  
        vec2 TargetPos = pClosestInfected->GetPos();    
        Input.m_TargetX = (int)(TargetPos.x - MyPos.x);    
        Input.m_TargetY = (int)(TargetPos.y - MyPos.y);    
            
		if(pClosestInfected && !GameServer()->Collision()->IntersectLine(MyPos, TargetPos, nullptr, nullptr))      
		{      
			pChr->SetActiveWeapon(WEAPON_LASER);  
			Input.m_Fire = 1;      
			m_LastGeneratorFireTick = Server()->Tick(); // 使用实例变量  
		}     
    } 
	if(Server()->Tick() - m_LastBotEmoteTick >= m_NextBotEmoteDelay)  
    {  
        // 基地Bot使用更温和的表情（0-7范围）  
        int RandomEmoticon = rand() % 8;  
          
        CNetMsg_Cl_Emoticon EmoteMsg;  
        EmoteMsg.m_Emoticon = RandomEmoticon;  
        GameServer()->OnEmoticonNetMessage(&EmoteMsg, m_ClientId);  
          
        // 基地Bot表情频率稍低（8-20秒随机间隔）  
        m_LastBotEmoteTick = Server()->Tick();  
        m_NextBotEmoteDelay = (8 + rand() % 13) * Server()->TickSpeed();  
    } 
}

void CPlayer::HandleRelicBossBot(CNetObj_PlayerInput &Input)  
{  
    if(!m_IsReadyToPlay)  
        m_IsReadyToPlay = true;  
    if(!GetCharacter())  
        return;  
    m_Afk = false;  
    UpdatePlaytime();  
    CCharacter *pChr = GetCharacter();  
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
  
    vec2 MyPos = pChr->GetPos();  
    vec2 *m_pPos = &MyPos; // 为了兼容KZBot代码  
  
    // 设置demonlimekitty皮肤和特殊颜色  
    str_copy(pChr->GetPlayer()->m_TeeInfos.m_aSkinName, "demonlimekitty",   
             sizeof(pChr->GetPlayer()->m_TeeInfos.m_aSkinName));  
    pChr->GetPlayer()->m_TeeInfos.m_UseCustomColor = true;  
    pChr->GetPlayer()->m_TeeInfos.m_ColorBody = 255 << 8; // 绿色身体  
    pChr->GetPlayer()->m_TeeInfos.m_ColorFeet = 255; // 红色脚部  
      
    // 给boss配置武器  
    pChr->GiveWeapon(WEAPON_HAMMER, false, -1);  
    pChr->GiveWeapon(WEAPON_GRENADE, false, -1);  
    pChr->GiveWeapon(WEAPON_SHOTGUN, false, -1);  
  
    // 获取召唤位置和活动范围限制  
    vec2 SpawnPos = pController->m_RelicBossSpawnPos;  
    float MaxRange = 50.0f * 32.0f; // 50格范围  
      
    // 限制活动范围在召唤位置50格内  
    if(distance(MyPos, SpawnPos) > MaxRange)  
    {  
        // 超出范围，向召唤点移动  
        vec2 Direction = normalize(SpawnPos - MyPos);  
        Input.m_Direction = Direction.x > 0 ? 1 : -1;  
        Input.m_TargetX = (int)(Direction.x * 200.0f);  
        Input.m_TargetY = (int)(Direction.y * 200.0f);  
        Input.m_Jump = 1; // 尝试跳跃回到范围内  
        return;  
    }  
  
    // 卡住检测逻辑  
    float MovementThreshold = 32.0f; // 1格的距离  
    if(distance(MyPos, m_LastZombiePos) > MovementThreshold)  
    {  
        // 位置有变化，更新记录  
        m_LastZombiePos = MyPos;  
        m_LastZombieMoveTime = Server()->Tick();  
    }  
    else  
    {  
        // 位置没有明显变化，检查是否卡住太久  
        if(Server()->Tick() - m_LastZombieMoveTime > ZOMBIE_STUCK_TIME)  
        {  
            // 卡住太久，自杀重生  
            pChr->Die(m_ClientId, WEAPON_SELF);  
            return;  
        }  
    }  
  
    // 清零所有输入  
    Input.m_Hook = 0;  
    Input.m_Fire = 0;  
    Input.m_Jump = 0;  
    Input.m_Direction = 0;  
  
    // 只寻找最近的人类玩家（不追踪基地bot）  
    CCharacter *pNearbyHuman = nullptr;  
    float NearbyHumanDistance = 999999.0f;  
  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(!GameServer()->m_apPlayers[i])  
            continue;  
  
        // 只追踪人类玩家，跳过基地bot和其他bot  
        if(!pController->IsHuman(i))  
            continue;  
  
        CCharacter *pHuman = GameServer()->m_apPlayers[i]->GetCharacter();  
        if(pHuman && pHuman->IsAlive())  
        {  
            float Distance = distance(MyPos, pHuman->GetPos());  
            if(Distance < NearbyHumanDistance)  
            {  
                NearbyHumanDistance = Distance;  
                pNearbyHuman = pHuman;  
            }  
        }  
    }  
  
    vec2 TargetPos;  
    bool HasTarget = false;  
    float TargetDistance = 0;  
  
    if(pNearbyHuman)  
    {  
        // 找到人类目标  
        TargetPos = pNearbyHuman->GetPos();  
        TargetDistance = NearbyHumanDistance;  
        HasTarget = true;  
    }  
  
    // 如果找到了目标，使用KZBot的智能移动逻辑  
    if(HasTarget)  
    {  
        // 设置瞄准  
        Input.m_TargetX = (int)(TargetPos.x - MyPos.x);  
        Input.m_TargetY = (int)(TargetPos.y - MyPos.y);  
  
        // KZBot移动逻辑变量  
        bool targetisup = false;  
        bool dontjump = false;  
        bool butjumpifwall = true;  
  
        // 借鉴KZBot的智能移动逻辑  
        if(((TargetPos.x - m_pPos->x < 0 ? (TargetPos.y - m_pPos->y < 0 ? TargetPos.x - m_pPos->x > TargetPos.y - m_pPos->y : (TargetPos.x - m_pPos->x)*-1 < TargetPos.y - m_pPos->y) : (TargetPos.y - m_pPos->y < 0 ? TargetPos.x - m_pPos->x < (TargetPos.y - m_pPos->y)*-1 : TargetPos.x - m_pPos->x < TargetPos.y - m_pPos->y)) && TargetPos.x > m_pPos->x - 500.0f && TargetPos.x < m_pPos->x + 500.0f))  
        {  
            // 目标在上方/下方  
            bool left = false, right = false;  
  
            if(TargetPos.y < m_pPos->y)  
            {  
                left = GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(-400.f,-400.f), nullptr, nullptr);  
                right = GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(400.f,-400.f), nullptr, nullptr);  
  
                if(left && right && !m_TryingDirectionSmart && !GameServer()->Collision()->IntersectLine(*m_pPos, *m_pPos + vec2(0,-350.f), nullptr, nullptr))  
                {  
                    Input.m_Direction = TargetPos.x > m_pPos->x ? 1 : -1;  
                    targetisup = true;  
                }  
                else if(!m_TryingDirectionSmart && !left)  
                {  
                    Input.m_Direction = -1;  
                    targetisup = true;  
                }  
                else if(!m_TryingDirectionSmart && !right)  
                {  
                    Input.m_Direction = 1;  
                    targetisup = true;  
                }  
                else  
                {  
                    if(!m_TryingDirectionSmart)  
                    {  
                        m_TryingDirectionSmart = TargetPos.x > m_pPos->x ? 1 : -1;  
                    }  
                    else  
                    {  
                        Input.m_Direction = m_TryingDirectionSmart;  
                    }  
                }  
            }  
            else  
            {  
                Input.m_Direction = TargetPos.x > m_pPos->x ? 1 : -1;  
            }  
        }  
        else  
        {  
            Input.m_Direction = TargetPos.x > m_pPos->x ? 1 : -1;  
        }  
  
        // 跳跃逻辑  
        if(targetisup && !dontjump)  
        {  
            Input.m_Jump = 1;  
        }  
        else if(butjumpifwall)  
        {  
            // 检测前方是否有墙壁  
            vec2 CheckPos = *m_pPos + vec2(Input.m_Direction * 64.0f, 0);  
            if(GameServer()->Collision()->IntersectLine(*m_pPos, CheckPos, nullptr, nullptr))  
            {  
                Input.m_Jump = 1;  
            }  
        }  
  
        // 重置智能方向状态（当到达目标附近时）  
        if(distance(*m_pPos, TargetPos) < 100.0f)  
        {  
            m_TryingDirectionSmart = 0;  
        }  
  
        // 武器选择和攻击逻辑  
		if(TargetDistance < 100.0f)  
		{  
			Input.m_WantedWeapon = WEAPON_HAMMER + 1; // 近距离用锤子  
			
			// 添加攻击节奏控制，类似僵尸bot  
			if(!m_LastZombieFire)  
			{  
				Input.m_Fire = 1;  
				m_LastZombieFire = true;  
			}  
			else  
			{  
				Input.m_Fire = 0;  
				m_LastZombieFire = false;  
			}  
		} 
        else if(TargetDistance < 300.0f)  
        {  
            Input.m_WantedWeapon = WEAPON_SHOTGUN + 1; // 中距离用霰弹枪  
            Input.m_Fire = 1;  
        }  
        else if(TargetDistance < 500.0f)  
        {  
            Input.m_WantedWeapon = WEAPON_GRENADE + 1; // 远距离用榴弹  
            Input.m_Fire = 1;  
        }  
  
        // 钩子逻辑  
        if(TargetDistance < 400.0f && TargetDistance > 150.0f)  
        {  
            // 每0.5秒才尝试一次钩子，降低命中率  
            if(Server()->Tick() % (Server()->TickSpeed() / 2) == 0)  
            {  
                // 添加碰撞检测，避免穿墙钩子  
                if(!GameServer()->Collision()->IntersectLine(MyPos, TargetPos, nullptr, nullptr))  
                {  
                    Input.m_Hook = 1;  
                }  
            }  
        }  
    }  
  
    // 定时发送随机表情    
    if(Server()->Tick() - m_LastBotEmoteTick >= m_NextBotEmoteDelay)    
    {    
  
        int RandomEmoticon = rand() % 16;    
          
        // 发送表情消息    
        CNetMsg_Cl_Emoticon EmoteMsg;    
        EmoteMsg.m_Emoticon = RandomEmoticon;    
        GameServer()->OnEmoticonNetMessage(&EmoteMsg, m_ClientId);    
          
  
        m_LastBotEmoteTick = Server()->Tick();    
        m_NextBotEmoteDelay = (10 + rand() % 21) * Server()->TickSpeed();    
    }  
	if(Server()->Tick() - m_LastBotMessageTick >= m_NextBotMessageDelay)    
	{    
		// 定义僵尸bot可能发送的随机消息  
		const char* ZombieMessages[] = {
			"吾，即是此地的法则，汝等，不过是闯入棋盘的尘埃。",
			"在绝对的“破灭”面前，你们所谓的“希望”，是对本王最大的不敬！",
			"听到了吗？是世界在为我的苏醒而悲鸣！",
			"本王的力量源自万古的孤寂！尔等凡躯，连理解这份伟大的资格都没有！",
			"这个腐朽的世界，将由我亲手“净化”！用绝望，来铺就我新的王座！",
			"弱者啊，你们的攻击甚至无法激起我心中一丝波澜。",
			"跪下！向这至高无上的黑暗宣誓效忠，我或可赐予你们一个无痛的终结。",
			"你们的命运？从踏入此地的那一刻起，就只剩下“化作我力量的一部分”这一条路！",
			"这并非杀戮，而是“恩赐”。我将把你们从生命的无聊中解放出来。",
			"哼，还在挣扎吗？就让你们见识一下，什么叫真正的“神之领域”！",
			"我将成为新世界唯一的神！而你们，将是第一批祭品！",
			"别用那种眼神看我。蝼蚁，连仰望天空的资格都没有。",
			"真是可悲的生物，竟妄图用光芒挑战“黑夜”本身。",
			"我的存在，便是历史的终点！",
			"结束了。你们的故事，不过是为本王传说增添的、微不足道的一行注脚。"
		};
		
		int MessageCount = sizeof(ZombieMessages) / sizeof(ZombieMessages[0]);  
		int RandomMessage = rand() % MessageCount;  
		
		// 发送随机消息到聊天  
		GameServer()->SendChat(m_ClientId, TEAM_ALL, ZombieMessages[RandomMessage]);  
		
		// 更新计时器，设置下次消息时间（10-30秒随机间隔）  
		m_LastBotMessageTick = Server()->Tick();  
		m_NextBotMessageDelay = (10 + rand() % 21) * Server()->TickSpeed();  
	}
  
    // 设置玩家标志  
    Input.m_PlayerFlags = PLAYERFLAG_PLAYING;  
}