#include <game/generated/protocol.h>    
#include <game/server/entities/character.h>    
#include <game/server/gamecontext.h>    
#include <game/server/player.h>    
#include <game/server/gamemodes/bausur/bausur.h>  
    
#include "bausur_landmine.h"    
    
CBausurLandmine::CBausurLandmine(CGameWorld *pGameWorld, vec2 Pos, int Owner, int Level, vec2 InitialVelocity) :    
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PROJECTILE, Pos, 16)    
{    
    m_Owner = Owner;    
    m_SpawnTick = Server()->Tick();    
    m_Level = Level;  
    m_Attached = false;  
    m_AttachPos = Pos;  
    m_LastEffectTick = 0;  
    m_Velocity = InitialVelocity;  
        
    GameWorld()->InsertEntity(this);    
}    
    
void CBausurLandmine::Reset()  
{  

    m_MarkedForDestroy = true;  
      

    CGameControllerBausur* pController = (CGameControllerBausur*)GameServer()->m_pController;  
    if(pController && m_Owner >= 0 && m_Owner < MAX_CLIENTS)  
    {  
        pController->UpdateLandmineAmmo(m_Owner);  
    }  
}
    
void CBausurLandmine::Tick()    
{    

    CCharacter* pOwner = GameServer()->GetPlayerChar(m_Owner);    
    if(!pOwner)    
    {    
        Reset();    
        return;    
    }    
   
    CGameControllerBausur* pController = (CGameControllerBausur*)GameServer()->m_pController;    
      

    if(!m_Attached)  
    {  

        m_Velocity.y += GameWorld()->m_Core.m_aTuning[0].m_Gravity;  
          

        vec2 NewPos = m_Pos + m_Velocity;  
          

        bool ShouldAttach = false;  
          
 
        if(m_Velocity.y > 0 && Collision()->CheckPoint(m_Pos.x, m_Pos.y + 16.0f))  
        {  
            ShouldAttach = true;  
        }  
          

        if(Collision()->CheckPoint(NewPos))  
        {  
            ShouldAttach = true;  
        }  
          

        if(m_Velocity.y > 0 && Collision()->CheckPoint(m_Pos.x, m_Pos.y + 32.0f) && length(m_Velocity) < 1.0f)  
        {  
            ShouldAttach = true;  
        }  
          
        if(ShouldAttach)  
        {  
 
            m_Attached = true;  
            m_AttachPos = m_Pos;  
            m_Velocity = vec2(0, 0);  
            GameServer()->CreateSound(m_AttachPos, SOUND_HOOK_ATTACH_GROUND, -1);  
        }  
        else  
        {  

            m_Pos = NewPos;  
            m_Velocity.x *= 0.98f;  
              

            if(Server()->Tick() - m_SpawnTick > Server()->TickSpeed() * 10)  
            {  
                Reset();  
                return;  
            }  
        }  
    }  
    else  
    {  

        CCharacter *pChr = (CCharacter*)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);    
        for(; pChr; pChr = (CCharacter*)pChr->TypeNext())    
        {    
            if(pChr && pChr->IsAlive())    
            {    
                int TargetClientId = pChr->GetPlayer()->GetCid();    
                    

                if(!pController->IsInfected(TargetClientId) && !pController->IsZombieBot(TargetClientId))    
                    continue;    
                    
                float Distance = distance(pChr->GetPos(), m_AttachPos);    
                if(Distance < 32.0f) // 触发距离  
                {    
                    // 触发多重爆炸  
                    int ExplosionCount = 1;  
                    if(m_Level >= 2) ExplosionCount = 2;  // Lv2: 2次爆炸  
                    if(m_Level >= 3) ExplosionCount = 3;  // Lv3: 3次爆炸  
                      
         
                    for(int i = 0; i < ExplosionCount; i++)  
                    {  
                        GameServer()->CreateExplosion(m_AttachPos, m_Owner, WEAPON_GRENADE, false, -1);  
                    }  
                      
                 
                    if(pController)  
                    {  
                        pController->UpdateLandmineAmmo(m_Owner);  
                    }  
                      
                    Reset();  
                    return;  
                }    
            }    
        }    
    }  
}
    
void CBausurLandmine::Snap(int SnappingClient)    
{    
    if(NetworkClipped(SnappingClient))    
        return;    
        
   
    GameServer()->SnapLaserObject(CSnapContext(GameServer()->GetClientVersion(SnappingClient)), GetId(),  
        m_Pos, m_Pos, Server()->Tick(), m_Owner, LASERTYPE_DOOR, 0, 0);  
}