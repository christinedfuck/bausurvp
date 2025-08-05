#ifndef GAME_SERVER_ENTITIES_TEAMMATE_BEACON_H  
#define GAME_SERVER_ENTITIES_TEAMMATE_BEACON_H  
  
#include "plasma.h"  
  
class CTeammateBeacon : public CPlasma  
{  
private:  
    int m_TargetClientId;      // 指向的目标玩家ID  
    float m_CircleRadius;      // 圆周半径  
    float m_Angle;             // 当前角度位置  
    vec2 m_CenterPos;          // 圆心位置（玩家位置）  
    int m_OwnerClientId;       // 信标所属玩家ID  
    vec2 m_LastTargetPos;      // 上次目标位置  
    vec2 m_LastCenterPos;      // 上次圆心位置  
    int m_LastUpdateTick;      // 上次更新的tick  
      
public:  
    CTeammateBeacon(CGameWorld *pGameWorld, vec2 CenterPos, float Radius,   
                   float Angle, int TargetClientId, int OwnerClientId);  
      
    void Tick() override;  
    void Snap(int SnappingClient) override;
    void UpdateCenterPos(vec2 NewCenter);  
      
    // 禁用碰撞检测，使其成为纯视觉效果  
    bool HitCharacter(CCharacter *pTarget)  { return false; }  
    bool HitObstacle(CCharacter *pTarget)  { return false; }  
    bool IsMarkedForDestroy() const { return m_MarkedForDestroy; }
      
    // 获取器函数  
    int GetTargetClientId() const {   
        if(this == nullptr) return -1;  
        return m_TargetClientId;   
    }  
      
    int GetOwnerClientId() const {   
        if(this == nullptr) return -1;  
        return m_OwnerClientId;   
    } 

    bool IsValidBeacon() const {  
        if(this == nullptr) return false;  
        return !m_MarkedForDestroy;  
    }  
};  
  
#endif