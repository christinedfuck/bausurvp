
#include "heart.h"  
#include <game/server/gamecontext.h>  
#include <game/server/gamecontroller.h>   
#include "../gamemodes/bausur/bausur.h"
#include <game/server/player.h>  
#include <game/server/entities/character.h>

  
CHeart::CHeart(CGameWorld *pGameWorld, vec2 Pos, int ForClientId, int HeartIndex) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PICKUP, Pos, 32)  
{  
    m_ForClientId = ForClientId;  
    m_HeartIndex = HeartIndex;  
    GameWorld()->InsertEntity(this);  
}  
  
vec2 CHeart::CalculateHeartOffset(vec2 PlayerPos)  
{  
    const float Radius = 64.0f;  
    float Angle = (m_HeartIndex * 2.0f * pi) / 4; // 4个爱心  
    return PlayerPos + vec2(cos(Angle) * Radius, sin(Angle) * Radius);  
}
  
void CHeart::Reset()  
{  
    m_MarkedForDestroy = true;  
}  
  
void CHeart::Tick()  
{  
    if(this == nullptr || m_MarkedForDestroy)  
        return;  
    if(m_ForClientId >= 0 && m_ForClientId < MAX_CLIENTS)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[m_ForClientId];  
        CGameControllerBausur *pBausurController = static_cast<CGameControllerBausur*>(GameServer()->m_pController);  
          
        if(!pPlayer || !pBausurController->IsDowned(m_ForClientId))  
        {  
            m_MarkedForDestroy = true;  
            return;  
        }  
                  if(CCharacter *pChr = pPlayer->GetCharacter())  
        {  

            vec2 PlayerPos = pChr->GetPos();  

            vec2 RelativePos = CalculateHeartOffset(PlayerPos);  
            m_Pos = RelativePos;  
        }  
    }  
}
  
void CHeart::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient) || m_MarkedForDestroy)  
        return;  
          
    CNetObj_Pickup *pP = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetId(), sizeof(CNetObj_Pickup)));  
    if(!pP)  
        return;  
          
    pP->m_X = (int)m_Pos.x;  
    pP->m_Y = (int)m_Pos.y;  
    pP->m_Type = POWERUP_HEALTH; 
    pP->m_Subtype = 0;  
}

