#ifndef GAME_SERVER_ENTITIES_DOWNED_BEACON_H    
#define GAME_SERVER_ENTITIES_DOWNED_BEACON_H    
    
#include "plasma.h"    
    
class CDownedPlayerBeacon : public CPlasma    
{    
private:    
    int m_DownedClientId;      // 指向的倒地玩家ID    
    float m_CircleRadius;      // 圆周半径    
    float m_Angle;             // 当前角度位置    
    vec2 m_CenterPos;          // 圆心位置（玩家位置）    
    int m_OwnerClientId;       // 信标所属玩家ID    
    vec2 m_LastDownedPos;      // 上次倒地玩家位置    
    vec2 m_LastCenterPos;      // 上次圆心位置    
    int m_LastUpdateTick;      // 上次更新的tick    
        
public:    
    CDownedPlayerBeacon(CGameWorld *pGameWorld, vec2 CenterPos, float Radius,     
                       float Angle, int DownedClientId, int OwnerClientId);    
        
    void Tick() override;    
    void Snap(int SnappingClient) override;  
    void UpdateCenterPos(vec2 NewCenter);    
        

    bool HitCharacter(CCharacter *pTarget)  { return false; }    
    bool HitObstacle(CCharacter *pTarget)  { return false; }    
    bool IsMarkedForDestroy() const { return m_MarkedForDestroy; }  
        
    // 获取器函数    
    int GetDownedClientId() const {     
        if(this == nullptr) return -1;    
        return m_DownedClientId;     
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