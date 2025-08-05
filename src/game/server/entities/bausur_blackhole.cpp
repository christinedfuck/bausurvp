#include <game/generated/protocol.h>  
#include <game/server/entities/character.h>  
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
  
#include "bausur_blackhole.h"  
  
CBausurBlackhole::CBausurBlackhole(CGameWorld *pGameWorld, vec2 Pos, int Owner, int Lifetime, float Range) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PROJECTILE, Pos, 14)  
{  
    m_Owner = Owner;  
    m_SpawnTick = Server()->Tick();  
    m_Lifetime = Lifetime;  
    m_Range = Range;  

    m_LastSoundTick = 0;  
    m_LastEffectTick = 0;  
      
    GameWorld()->InsertEntity(this);  
}  
  
void CBausurBlackhole::Reset()  
{  
    m_MarkedForDestroy = true;  
}  
  
void CBausurBlackhole::Tick()  
{  
    // 检查生命周期  
    if(m_Lifetime > 0 && Server()->Tick() - m_SpawnTick > m_Lifetime)  
    {  
        Reset();  
        return;  
    }  
      
 
    CCharacter* pOwner = GameServer()->GetPlayerChar(m_Owner);  
    if(!pOwner)  
    {  
        Reset();  
        return;  
    }  
      

    CGameControllerBausur* pController = (CGameControllerBausur*)GameServer()->m_pController;  
      
    // 对范围内的角色施加引力  
    CCharacter *pChr = (CCharacter*)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);  
    for(; pChr; pChr = (CCharacter*)pChr->TypeNext())  
    {  
        if(pChr && pChr->IsAlive())  
        {  
            int TargetClientId = pChr->GetPlayer()->GetCid();  
              

            if(pController->IsHuman(TargetClientId))  
                continue;  
              
            // 只吸引感染者和僵尸Bot  
            if(!pController->IsInfected(TargetClientId) && !pController->IsZombieBot(TargetClientId))  
                continue;  
              
            float Distance = distance(pChr->GetPos(), m_Pos);  
            if(Distance > m_Range)  
                continue;  
              
            // 施加向心引力  
            vec2 ForceDir = normalize(m_Pos - pChr->GetPos());  
            pChr->AddVelocity(ForceDir);  
              
            // 如果距离太近，造成伤害或击杀  
            if(Distance < 20.0f)  
            {  
                pChr->Die(m_Owner, WEAPON_GRENADE, true);
            }  
        }  
    }  
}
  
void CBausurBlackhole::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient))  
        return;  
      
    CCharacter* pOwner = GameServer()->GetPlayerChar(m_Owner);  
    if(!pOwner)  
        return;  
      

    if(Server()->Tick() % 4 == 0)  
    {  

        GameServer()->CreateDeath(m_Pos, m_Owner, -1);  
    }  
}