#ifndef GAME_SERVER_ENTITIES_SUPPLY_BOX_H  
#define GAME_SERVER_ENTITIES_SUPPLY_BOX_H  
  
#include <game/server/entity.h>  
  
class CSupplyBox : public CEntity  
{  
public:  
    CSupplyBox(CGameWorld *pGameWorld, vec2 Pos, int BoxSize = 1);  
    ~CSupplyBox() override;  
  
    void Reset() override;  
    void Tick() override;  
    void Snap(int SnappingClient) override;  
  
    bool IsDestroyed() const { return m_MarkedForDestroy; }  
    bool IsOpened() const { return m_IsOpened; }  
      
    // 玩家交互检测  
    void CheckPlayerProximity();  
    void OpenBox();  
  
private:  
    // 箱子状态  
    bool m_IsOpened;  
    int m_BoxSize;  
    float m_LatchProgress;  
      

    int m_LaserIDs[5]; 
      
    // 交互相关  
    int m_LastPlayerCheckTick;  
    bool m_PlayerNearby;  
      
    // 内部方法  
    void CreateLasers();  
    void UpdateLatchPosition();  
    void SpawnReward();  
    void DestroyLasers();  
};  
  
#endif