#include "freeze_trap.h"  
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
#include <game/server/entities/character.h>  
#include <game/server/gamemodes/bausur/bausur.h>  
  
CFreezeTrap::CFreezeTrap(CGameWorld *pGameWorld, vec2 Pos, int Owner)  
    : CEntity(pGameWorld, CGameWorld::ENTTYPE_PROJECTILE, Pos)  
{  
    m_Owner = Owner;  
      
 
    m_StartPos = vec2(Pos.x - TRAP_WIDTH/2, Pos.y);  
    m_EndPos = vec2(Pos.x + TRAP_WIDTH/2, Pos.y);  
      
    GameWorld()->InsertEntity(this);  
}  
  
void CFreezeTrap::Reset()  
{  
    m_MarkedForDestroy = true; 
}  
  
void CFreezeTrap::Tick()  
{  

    for(auto& pair : m_aZombieCooldowns)  
    {  
        if(pair.second > 0)  
            pair.second--;  
    }  
      

    CCharacter *pChar = (CCharacter *)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);  
    for(; pChar; pChar = (CCharacter *)pChar->TypeNext())  
    {  
        if(!pChar->IsAlive())  
            continue;  
              
        CPlayer *pPlayer = pChar->GetPlayer();  
        if(!pPlayer)  
            continue;  
              
        int ClientId = pPlayer->GetCid();  
        CGameControllerBausur* pController = (CGameControllerBausur*)GameServer()->m_pController;  
          

        if(!pController->IsZombieBot(ClientId) && !pController->IsInfected(ClientId))  
            continue;  

        if(!CanFreezeZombie(ClientId))  
            continue;  

        if(pChar->GetPos().y >= m_StartPos.y - 16 && pChar->GetPos().y <= m_StartPos.y + 16 &&  
           pChar->GetPos().x >= m_StartPos.x && pChar->GetPos().x <= m_EndPos.x)  
        {  

            if(pChar->Freeze(7))  
            {  
                SetZombieCooldown(ClientId); 
                  
             
                GameServer()->CreateDamageInd(pChar->GetPos(), 0, 7, -1);  
            }  
        }  
    }  
}  
  
bool CFreezeTrap::CanFreezeZombie(int ClientId) const  
{  
    auto it = m_aZombieCooldowns.find(ClientId);  
    return it == m_aZombieCooldowns.end() || it->second <= 0;  
}  
  
void CFreezeTrap::SetZombieCooldown(int ClientId)  
{  
    m_aZombieCooldowns[ClientId] = COOLDOWN_DURATION;  
}  
  
void CFreezeTrap::Snap(int SnappingClient)  
{  

    CNetObj_Laser *pObj1 = static_cast<CNetObj_Laser *>(Server()->SnapNewItem(NETOBJTYPE_LASER, GetId(), sizeof(CNetObj_Laser)));  
    if(!pObj1)  
        return;  
          
    pObj1->m_X = (int)m_StartPos.x;  
    pObj1->m_Y = (int)m_StartPos.y;  
    pObj1->m_FromX = (int)m_EndPos.x;  
    pObj1->m_FromY = (int)m_EndPos.y;  
    pObj1->m_StartTick = Server()->Tick();  
      
 
    CNetObj_Laser *pObj2 = static_cast<CNetObj_Laser *>(Server()->SnapNewItem(NETOBJTYPE_LASER, GetId() + 1000, sizeof(CNetObj_Laser)));  
    if(!pObj2)  
        return;  
          
    pObj2->m_X = (int)m_EndPos.x;  
    pObj2->m_Y = (int)m_EndPos.y;  
    pObj2->m_FromX = (int)m_StartPos.x;  
    pObj2->m_FromY = (int)m_StartPos.y;  
    pObj2->m_StartTick = Server()->Tick();  
}