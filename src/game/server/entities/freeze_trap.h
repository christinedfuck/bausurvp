#ifndef GAME_SERVER_ENTITIES_FREEZE_TRAP_H  
#define GAME_SERVER_ENTITIES_FREEZE_TRAP_H  
  
#include <game/server/entity.h>  
#include <map>  
  
class CFreezeTrap : public CEntity  
{  
public:  
    CFreezeTrap(CGameWorld *pGameWorld, vec2 Pos, int Owner);  
      
    void Reset() override;  
    void Tick() override;  
    void Snap(int SnappingClient) override;  
      
    int GetOwner() const { return m_Owner; }  
    bool IsMarkedForDestroy() const { return m_MarkedForDestroy; }  
    bool CanFreezeZombie(int ClientId) const;  
    void SetZombieCooldown(int ClientId);  
      
private:  
    int m_Owner;           // 陷阱所有者  
    vec2 m_StartPos;       // 激光起始位置  
    vec2 m_EndPos;         // 激光结束位置  
    std::map<int, int> m_aZombieCooldowns; 
      
    static const int FREEZE_DURATION = 7 * 50; 
    static const int COOLDOWN_DURATION = 10 * 50;  
    static const int TRAP_WIDTH = 5 * 32;       
};  
  
#endif