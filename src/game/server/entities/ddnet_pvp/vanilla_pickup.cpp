/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */

#include <game/generated/protocol.h>
#include <game/mapitems.h>
#include <game/teamscore.h>

#include <game/server/entities/character.h>
#include <game/server/gamecontext.h>
#include <game/server/player.h>

#include "vanilla_pickup.h"

static constexpr int gs_PickupPhysSize = 14;

CVanillaPickup::CVanillaPickup(CGameWorld *pGameWorld, int Type, int SubType, int Layer, int Number, vec2 InitialVelocity, int LifeTime) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PICKUP, vec2(0, 0), gs_PickupPhysSize)  
{  
    m_Type = Type;  
    m_Subtype = SubType;  
    m_Layer = Layer;  
    m_Number = Number;  
    m_Core = InitialVelocity;  // 设置初始速度  
    m_LifeTime = LifeTime;     // 设置生命周期  
  
    int SpawnDelay = m_Type == POWERUP_NINJA ? 90 : 0;  
    if(SpawnDelay > 0)  
        m_SpawnTick = Server()->Tick() + Server()->TickSpeed() * SpawnDelay;  
    else  
        m_SpawnTick = -1;  
  
    GameWorld()->InsertEntity(this);  
}

void CVanillaPickup::Reset()
{
	m_MarkedForDestroy = true;
}

void CVanillaPickup::Tick()
{
	if(m_LifeTime > 0)  
    {  
        m_LifeTime--;  
        if(m_LifeTime <= 0)  
        {  
            m_MarkedForDestroy = true;  
            return;  
        }  
    } 
	Move();

	// wait for respawn
	if(m_SpawnTick > 0)
	{
		if(Server()->Tick() > m_SpawnTick)
		{
			// respawn
			m_SpawnTick = -1;

			if(m_Type == POWERUP_WEAPON)
				GameServer()->CreateSound(m_Pos, SOUND_WEAPON_SPAWN);
		}
		else
			return;
	}
	if(m_DisplayOnly)  
    	return;
	// Check if a player intersected us
	CCharacter *pChr = GameWorld()->ClosestCharacter(m_Pos, GetProximityRadius() + ms_CollisionExtraSize, 0);
	if(pChr && pChr->IsAlive())
	{
		CPlayer *pPlayer = pChr->GetPlayer();  
        if(pPlayer)  
        {  
            CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
            if(pController && (pController->IsZombieBot(pPlayer->GetCid()) || pController->IsInfected(pPlayer->GetCid())))  
                return; // 僵尸Bot和感染者不能捡拾  
        }  
		if(m_Layer == LAYER_SWITCH && m_Number > 0 && !Switchers()[m_Number].m_aStatus[pChr->Team()])
			return;

		bool Picked = false;
		// player picked us up, is someone was hooking us, let them go
		switch(m_Type)
		{
		case POWERUP_HEALTH:
			if(pChr->IncreaseHealth(1))
			{
				Picked = true;
				GameServer()->CreateSound(m_Pos, SOUND_PICKUP_HEALTH, pChr->TeamMask());
			}
			break;

		case POWERUP_ARMOR:
			if(pChr->IncreaseArmor(1))
			{
				Picked = true;
				GameServer()->CreateSound(m_Pos, SOUND_PICKUP_ARMOR, pChr->TeamMask());
			}
			break;

		case POWERUP_WEAPON:

			if(m_Subtype >= 0 && m_Subtype < NUM_WEAPONS && (!pChr->GetWeaponGot(m_Subtype) || pChr->GetWeaponAmmo(m_Subtype) != -1))
			{
				if(pChr->GetWeaponAmmo(m_Subtype) < 10)
				{
					pChr->GiveWeapon(m_Subtype, false, 10);
					if(m_Subtype == WEAPON_GRENADE)  
					{  
						CGameControllerBausur* pController = (CGameControllerBausur*)GameServer()->m_pController;  
						if(pController && pController->GetPlayerWeaponLevel(pChr->GetPlayer()->GetCid(), WEAPON_GRENADE) == 0)  
						{  
							pController->SetPlayerWeaponLevel(pChr->GetPlayer()->GetCid(), WEAPON_GRENADE, 1);  
						}  
					}

					if(m_Subtype == WEAPON_GRENADE)
						GameServer()->CreateSound(m_Pos, SOUND_PICKUP_GRENADE, pChr->TeamMask());
					else if(m_Subtype == WEAPON_SHOTGUN)
						GameServer()->CreateSound(m_Pos, SOUND_PICKUP_SHOTGUN, pChr->TeamMask());
					else if(m_Subtype == WEAPON_LASER)
						GameServer()->CreateSound(m_Pos, SOUND_PICKUP_SHOTGUN, pChr->TeamMask());

					if(pChr->GetPlayer())
						GameServer()->SendWeaponPickup(pChr->GetPlayer()->GetCid(), m_Subtype);
					Picked = true;
				}
			}
			break;

		case POWERUP_NINJA:
		{
			Picked = true;

			// activate ninja on target player
			pChr->GiveNinja();

			// loop through all players, setting their emotes
			CCharacter *pC = static_cast<CCharacter *>(GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER));
			for(; pC; pC = (CCharacter *)pC->TypeNext())
			{
				if(pC != pChr)
					pC->SetEmote(EMOTE_SURPRISE, Server()->Tick() + Server()->TickSpeed());
			}

			pChr->SetEmote(EMOTE_ANGRY, Server()->Tick() + 1200 * Server()->TickSpeed() / 1000);
			break;
		}
		default:
			break;
		};

		if(Picked)
		{
			char aBuf[256];
			str_format(aBuf, sizeof(aBuf), "pickup player='%d:%s' item=%d",
				pChr->GetPlayer()->GetCid(), Server()->ClientName(pChr->GetPlayer()->GetCid()), m_Type);
			GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_DEBUG, "game", aBuf);
			int RespawnTime = m_Type == POWERUP_NINJA ? 90 : 15;
			if(RespawnTime >= 0)
				m_SpawnTick = Server()->Tick() + Server()->TickSpeed() * RespawnTime;
		}
	}
}

void CVanillaPickup::TickPaused()
{
	if(m_SpawnTick != -1)
		++m_SpawnTick;
}

void CVanillaPickup::Snap(int SnappingClient)
{
	if(m_SpawnTick != -1 || NetworkClipped(SnappingClient))
		return;

	int SnappingClientVersion = GameServer()->GetClientVersion(SnappingClient);
	bool Sixup = Server()->IsSixup(SnappingClient);

	if(SnappingClientVersion < VERSION_DDNET_ENTITY_NETOBJS)
	{
		CCharacter *pChar = GameServer()->GetPlayerChar(SnappingClient);

		if(SnappingClient != SERVER_DEMO_CLIENT && (GameServer()->m_apPlayers[SnappingClient]->GetTeam() == TEAM_SPECTATORS || GameServer()->m_apPlayers[SnappingClient]->IsPaused()) && GameServer()->m_apPlayers[SnappingClient]->m_SpectatorId != SPEC_FREEVIEW)
			pChar = GameServer()->GetPlayerChar(GameServer()->m_apPlayers[SnappingClient]->m_SpectatorId);

		int Tick = (Server()->Tick() % Server()->TickSpeed()) % 11;
		if(pChar && pChar->IsAlive() && m_Layer == LAYER_SWITCH && m_Number > 0 && !Switchers()[m_Number].m_aStatus[pChar->Team()] && !Tick)
			return;
	}

	GameServer()->SnapPickup(CSnapContext(SnappingClientVersion, Sixup), GetId(), m_Pos, m_Type, m_Subtype, m_Number, PICKUPFLAG_NO_PREDICT);
}

void CVanillaPickup::Move()  
{  
    // 每帧都更新，提供最流畅的物理效果  
      
    // 添加重力效果  
    m_Core.y += 0.5f; // 重力加速度  
      
    // 检查地面碰撞  
    vec2 NewPos = m_Pos + m_Core;  
    if(Collision()->CheckPoint(NewPos.x, NewPos.y + 16.0f))  
    {  
        // 碰到地面，停止垂直移动并添加摩擦力  
        m_Core.y = 0;  
        m_Core.x *= 0.95f; // 摩擦力  
    }  
    else  
    {  
        // 应用物理移动  
        Collision()->MoverSpeed(m_Pos.x, m_Pos.y, &m_Core);  
        m_Pos += m_Core;  
    }  
}
