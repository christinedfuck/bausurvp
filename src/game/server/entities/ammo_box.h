#ifndef GAME_SERVER_ENTITIES_AMMO_BOX_H  
#define GAME_SERVER_ENTITIES_AMMO_BOX_H  
  
#include <game/server/entity.h>  
  
class CAmmoBox : public CEntity  
{  
public:  
    CAmmoBox(CGameWorld *pGameWorld, vec2 Pos, vec2 TargetPos);  
    ~CAmmoBox() override;  
  
    void Reset() override;  
    void Tick() override;  
    void Snap(int SnappingClient) override;  
  
    bool IsLanded() const { return m_IsLanded; }  
    bool IsDestroyed() const { return m_MarkedForDestroy; }  
    int GetAmmoCount() const { return m_AmmoCount; }  
      
    // 玩家交互功能  
    void OnHammerHit(int ClientId);  
    bool CanBeUsed() const { return m_IsLanded && m_AmmoCount > 0; }  
  
private:  
    // 状态变量  
    bool m_IsLanded;  
    int m_AmmoCount;  
    vec2 m_TargetPos;  
    float m_FallSpeed;  
      

    int m_LaserIDs[15];  
      
    // 交互相关  
    int m_LastUseTick;  
    static const int USE_COOLDOWN = 30; // 0.5秒冷却时间  
      
    // 内部方法  
    void UpdatePosition();  
    void CreateBoxLasers();  
    void CreateParachuteLasers();  
    void CreateGrenadeLasers();  
    void RefillPlayerAmmo(int ClientId);  
};  
  
#endif