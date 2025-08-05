#include "downed_beacon.h"    
#include "character.h"    
    
#include <engine/server.h>    
#include <game/server/gamecontext.h>    
#include <game/server/gamemodes/bausur/bausur.h>   
#include <game/server/player.h>   
  
CDownedPlayerBeacon::CDownedPlayerBeacon(CGameWorld *pGameWorld, vec2 CenterPos, float Radius,       
                                        float Angle, int DownedClientId, int OwnerClientId) :      
    CPlasma(pGameWorld, CenterPos + vec2(cos(Angle), sin(Angle)) * Radius,       
            vec2(1, 0), false, false, OwnerClientId)      
{      
    m_DownedClientId = DownedClientId;      
    m_CircleRadius = Radius;      
    m_Angle = Angle;      
    m_CenterPos = CenterPos;      
    m_OwnerClientId = OwnerClientId;      
          
    SetLifeTime(-1);  
     
    m_Pos = m_CenterPos + vec2(cos(m_Angle), sin(m_Angle)) * m_CircleRadius;    
      
    m_LastDownedPos = vec2(0, 0);    
    m_LastCenterPos = CenterPos;    
    m_LastUpdateTick = 0;    
}  
  
void CDownedPlayerBeacon::Tick()      
{      
    
    CCharacter *pOwner = GameServer()->GetPlayerChar(m_OwnerClientId);      
    if(!pOwner || !pOwner->IsAlive())      
    {      
        Reset();      
        return;      
    }      
          
    
    CCharacter *pDowned = GameServer()->GetPlayerChar(m_DownedClientId);      
    if(!pDowned || !pDowned->IsAlive())      
    {      
        Reset();      
        return;      
    }      
          
    // 检查游戏模式   
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;      
    if(!pController->IsHuman(m_OwnerClientId) || !pController->IsDowned(m_DownedClientId))      
    {      
        Reset();      
        return;      
    }      
          
    // 获取当前位置    
    vec2 NewCenterPos = pOwner->GetPos();    
    vec2 NewDownedPos = pDowned->GetPos();    
        
   
    bool ShouldUpdate = false;    
        
    // 检查是否是首次更新    
    if(m_LastUpdateTick == 0)    
    {    
        ShouldUpdate = true;    
    }    
    // 检查位置变化    
    else if(distance(NewCenterPos, m_LastCenterPos) > 2.0f ||     
            distance(NewDownedPos, m_LastDownedPos) > 2.0f)    
    {    
        ShouldUpdate = true;    
    }    
 
    else if(Server()->Tick() - m_LastUpdateTick > Server()->TickSpeed() * 5)    
    {    
        ShouldUpdate = true;    
    }    
        
    if(ShouldUpdate)    
    {    
    
        m_CenterPos = NewCenterPos;    
            
      
        vec2 DownedDir = normalize(NewDownedPos - m_CenterPos);      
        m_Pos = m_CenterPos + DownedDir * m_CircleRadius;    
            

        m_LastCenterPos = NewCenterPos;    
        m_LastDownedPos = NewDownedPos;    
        m_LastUpdateTick = Server()->Tick();    
    }    
}  
  
void CDownedPlayerBeacon::Snap(int SnappingClient)  
{  

    if(SnappingClient != m_OwnerClientId)  
        return;  
      
 
    CPlayer *pPlayer = GameServer()->m_apPlayers[SnappingClient];  
    if(!pPlayer)  
        return;  
          
    CCharacter *pChar = pPlayer->GetCharacter();  
    if(!pChar || !pChar->IsAlive())  
        return;  
      

    bool Stationary = abs(pChar->Core()->m_Vel.x) <= 1 && abs(pChar->Core()->m_Vel.y) <= 1;  
    if(!Stationary)  
        return;  
 
    CNetObj_Projectile *pProj = static_cast<CNetObj_Projectile *>(  
        Server()->SnapNewItem(NETOBJTYPE_PROJECTILE, GetId(), sizeof(CNetObj_Projectile)));  
    if(!pProj)  
        return;  
  

    pProj->m_X = (int)m_Pos.x;  
    pProj->m_Y = (int)m_Pos.y;  
    pProj->m_VelX = 0;  
    pProj->m_VelY = 0;  
    pProj->m_StartTick = Server()->Tick();  
    pProj->m_Type = WEAPON_GRENADE; 
}