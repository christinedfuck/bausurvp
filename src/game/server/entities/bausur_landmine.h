#ifndef GAME_SERVER_ENTITIES_BAUSUR_LANDMINE_H    
#define GAME_SERVER_ENTITIES_BAUSUR_LANDMINE_H    
    
#include <game/server/entity.h>    
    
class CBausurLandmine : public CEntity    
{    
public:    
    CBausurLandmine(CGameWorld *pGameWorld, vec2 Pos, int Owner, int Level = 1, vec2 InitialVelocity = vec2(0, 0));    
    
    void Reset() override;    
    void Tick() override;    
    void Snap(int SnappingClient) override;    
      
    int GetOwner() const { return m_Owner; }  
    int GetLevel() const { return m_Level; }  
    bool IsMarkedForDestroy() const { return m_MarkedForDestroy; }
    vec2 GetPos() const { return m_Attached ? m_AttachPos : m_Pos; }
    
private:    
    int m_Owner;    
    int m_SpawnTick;    
    int m_Level;         
    bool m_Attached;     
    vec2 m_AttachPos;   
    vec2 m_Velocity;   
    int m_LastEffectTick;  
};    
    
#endif