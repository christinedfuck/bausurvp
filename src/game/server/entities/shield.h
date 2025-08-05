#ifndef GAME_SERVER_ENTITIES_SHIELD_H  
#define GAME_SERVER_ENTITIES_SHIELD_H  
  
#include <game/server/entity.h>  
  
class CShield : public CEntity  
{  
private:  
    int m_ForBaseIndex;    
    float m_Angle;        
    float m_BaseRadius;     
    vec2 m_BaseCenter;      
      
public:  
    CShield(CGameWorld *pGameWorld, vec2 BaseCenter, int BaseIndex, float InitialAngle);  
    ~CShield() override;  
      
    void Tick() override;  
    void Snap(int SnappingClient) override;  
    void Reset() override;  
      
    int GetForBaseIndex() const { return m_ForBaseIndex; }  
    void UpdatePosition(float NewAngle);  
    bool IsDestroyed() const { return m_MarkedForDestroy; }  
};  
  
#endif