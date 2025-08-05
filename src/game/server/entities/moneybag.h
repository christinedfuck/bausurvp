#ifndef GAME_SERVER_ENTITIES_MONEYBAG_H  
#define GAME_SERVER_ENTITIES_MONEYBAG_H  
  
#include <game/server/entity.h>  
  
class CMoneyBag : public CEntity  
{  
public:  
    static const int ms_CollisionExtraSize = 6;  
      
    CMoneyBag(CGameWorld *pGameWorld, vec2 Pos, int CoinAmount, int KillerId = -1, vec2 VictimVel = vec2(0, 0)); 
      
    void Reset() override;  
    void Tick() override;  
    void TickPaused() override;  
    void Snap(int SnappingClient) override;  
      
    int GetCoinAmount() const { return m_CoinAmount; }  
    int GetKillerId() const { return m_KillerId; }  
    bool IsDestroyed() const {     
    if(this == nullptr) return true;    
    return m_MarkedForDestroy;     
    }
  
private:  
    int m_CoinAmount;       // 金币数量  
    int m_KillerId;         // 击杀者ID，-1表示地图生成  
    int m_SpawnTick;        // 生成时间  
    int m_AutoFlyTick;      // 自动飞向击杀者的时间点  
    bool m_Picked;          // 是否已被拾取  
      
    void FlyToKiller();     // 飞向击杀者的逻辑  

    vec2 m_Vel;              // 速度向量  
    bool m_IsGrounded;       // 是否接触地面  
    int m_BounceCount;       // 反弹次数  
    float m_Friction;        // 摩擦系数  
    float m_Elasticity;      // 弹性系数 
    bool m_FlyingToKiller;   // 是否正在飞向击杀者  
    float m_InitialAmount;   // 初始速度影响因子  
};  
  
#endif