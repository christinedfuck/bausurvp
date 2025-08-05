#include "teammate_beacon.h"  
#include "character.h"  
  
#include <engine/server.h>  
#include <game/server/gamecontext.h>  
#include <game/server/gamemodes/bausur/bausur.h>  
#include <game/server/player.h>  
  
CTeammateBeacon::CTeammateBeacon(CGameWorld *pGameWorld, vec2 CenterPos, float Radius,     
                                float Angle, int TargetClientId, int OwnerClientId) :    
    CPlasma(pGameWorld, CenterPos + vec2(cos(Angle), sin(Angle)) * Radius,     
            vec2(1, 0), false, false, OwnerClientId)    
{    
    m_TargetClientId = TargetClientId;    
    m_CircleRadius = Radius;    
    m_Angle = Angle;    
    m_CenterPos = CenterPos;    
    m_OwnerClientId = OwnerClientId;    
        
    // 不直接设置 m_LifeTime，让基类使用默认值  
    SetLifeTime(-1);
    // 计算初始位置    
    m_Pos = m_CenterPos + vec2(cos(m_Angle), sin(m_Angle)) * m_CircleRadius;  
    
    m_LastTargetPos = vec2(0, 0);  
    m_LastCenterPos = CenterPos;  
    m_LastUpdateTick = 0;  
}
  
void CTeammateBeacon::Tick()    
{    
    // 检查所属玩家是否还存在    
    CCharacter *pOwner = GameServer()->GetPlayerChar(m_OwnerClientId);    
    if(!pOwner || !pOwner->IsAlive())    
    {    
        Reset();    
        return;    
    }    
        
    // 检查目标玩家是否还存在    
    CCharacter *pTarget = GameServer()->GetPlayerChar(m_TargetClientId);    
    if(!pTarget || !pTarget->IsAlive())    
    {    
        Reset();    
        return;    
    }    
        
    // 检查游戏模式，确保两个玩家都是人类    
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;    
    if(!pController->IsHuman(m_OwnerClientId) || !pController->IsHuman(m_TargetClientId))    
    {    
        Reset();    
        return;    
    }    
        
    // 获取当前位置  
    vec2 NewCenterPos = pOwner->GetPos();  
    vec2 NewTargetPos = pTarget->GetPos();  
      
    // 只有当位置发生明显变化时才更新（阈值设为2.0f像素）  
    bool ShouldUpdate = false;  
      
    // 检查是否是首次更新  
    if(m_LastUpdateTick == 0)  
    {  
        ShouldUpdate = true;  
    }  
    // 检查位置变化  
    else if(distance(NewCenterPos, m_LastCenterPos) > 2.0f ||   
            distance(NewTargetPos, m_LastTargetPos) > 2.0f)  
    {  
        ShouldUpdate = true;  
    }  
    // 或者每5秒强制更新一次，防止长时间不更新  
    else if(Server()->Tick() - m_LastUpdateTick > Server()->TickSpeed() * 5)  
    {  
        ShouldUpdate = true;  
    }  
      
    if(ShouldUpdate)  
    {  
        // 更新圆心位置  
        m_CenterPos = NewCenterPos;  
          
        // 计算指向目标的方向，并将信标放在该方向上    
        vec2 TargetDir = normalize(NewTargetPos - m_CenterPos);    
        m_Pos = m_CenterPos + TargetDir * m_CircleRadius;  
          
        // 记录更新信息  
        m_LastCenterPos = NewCenterPos;  
        m_LastTargetPos = NewTargetPos;  
        m_LastUpdateTick = Server()->Tick();  
    }  
}
  
void CTeammateBeacon::UpdateCenterPos(vec2 NewCenter)    
{    
    // 只有当位置变化足够大时才更新  
    if(distance(NewCenter, m_CenterPos) > 2.0f)  
    {  
        m_CenterPos = NewCenter;  
        m_LastCenterPos = NewCenter;  
          
        // 重新计算指向目标的位置  
        CCharacter *pTarget = GameServer()->GetPlayerChar(m_TargetClientId);  
        if(pTarget && pTarget->IsAlive())  
        {  
            vec2 TargetDir = normalize(pTarget->GetPos() - m_CenterPos);    
            m_Pos = m_CenterPos + TargetDir * m_CircleRadius;  
        }  
    }  
}

void CTeammateBeacon::Snap(int SnappingClient)  
{  
    // 只有信标的所有者才能看到这个信标  
    if(SnappingClient != m_OwnerClientId)  
        return;  
    CPlayer *pPlayer = GameServer()->m_apPlayers[SnappingClient];  
    if(!pPlayer)  
        return;  
          
    CCharacter *pChar = pPlayer->GetCharacter();  
    if(!pChar || !pChar->IsAlive())  
        return;  
      
    // 使用与客户端渲染相同的静止判断逻辑  
    bool Stationary = abs(pChar->Core()->m_Vel.x) <= 1 && abs(pChar->Core()->m_Vel.y) <= 1;  
      
    if(!Stationary)  
        return; 
    // 调用父类的 Snap 函数来实际发送数据  
    CPlasma::Snap(SnappingClient);  
}