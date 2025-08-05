#ifndef GAME_SERVER_ENTITIES_TURRET_H  
#define GAME_SERVER_ENTITIES_TURRET_H  
  
#include "previewable_entity.h"  
  
class CTurret : public CPreviewableEntity  
{  
private:  
    int m_AttackRange;          // 攻击范围  
    int m_AttackCooldown;       // 攻击冷却时间(tick)  
    int m_LastAttackTick;       // 上次攻击时间  
    int m_Health;               // 炮台血量  
    int m_MaxHealth;            // 最大血量  
    int m_BaseLaserIds[8];      // 底座八边形的激光ID  
    int m_BarrelLaserId;        // 炮管激光ID  
    int m_SupportLaserIds[2];   // 支架激光ID  
    int m_AimLaserId;           // 瞄准线激光ID  
    CCharacter* m_pCurrentTarget;    // 当前锁定的目标  
    int m_LastDamageTick;           // 上次造成伤害的时间  
    int m_DamageInterval;           // 伤害间隔（1秒 = Server()->TickSpeed()）  
    int m_DamagePerSecond;          // 每秒伤害值
    int m_HeartLaserId;   
    bool m_HasBeenPlaced; 
      
public:  
    CTurret(CGameWorld *pGameWorld, vec2 Pos, int OwnerId);  
    ~CTurret();
    void Tick() override;  
    void Snap(int SnappingClient) override;  
    void OnPlaced() override;  
    void OnPreviewDestroy() override;  
      
    // 炮台特有方法  
    void AttackNearbyZombies();  
    CCharacter* FindNearestZombie();  
    void TakeDamage(int Damage);  
    bool IsDestroyed() const { return m_Health <= 0; }  
    bool IsMarkedForDestroy() const { return m_MarkedForDestroy; }  
    void Reset() override { m_MarkedForDestroy = true; }
      
    // 获取器  
    int GetHealth() const { return m_Health; }  
    int GetMaxHealth() const { return m_MaxHealth; }  
    void SaveCurrentState() override  ;
    void RestoreState() override;
    void OnReEditStarted() override;
};  
  
#endif