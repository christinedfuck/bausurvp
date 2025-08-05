#ifndef GAME_SERVER_ENTITIES_BAUSUR_BLACKHOLE_H  
#define GAME_SERVER_ENTITIES_BAUSUR_BLACKHOLE_H  
  
#include <game/server/entity.h>  
  
class CBausurBlackhole : public CEntity  
{  
public:  
    CBausurBlackhole(CGameWorld *pGameWorld, vec2 Pos, int Owner, int Lifetime = -1, float Range = 500.0f);  
  
    void Reset() override;  
    void Tick() override;  
    void Snap(int SnappingClient) override;  
  
private:  
    int m_Owner;  
    int m_SpawnTick;  
    int m_Lifetime;  
    float m_Range;  
    int m_LastSoundTick;    
    int m_LastEffectTick;  
};  
  
#endif