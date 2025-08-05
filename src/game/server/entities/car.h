#pragma once  
  
#include <game/server/entity.h>  
  
enum  
{  
    CAR_EXTRA_IDS = 2,  
    CAR_MAX_SPEED = 25,  
    CAR_SPEED = 2,  
    CAR_ACCEL = 2,  
};  
  
class CCar : public CEntity  
{  
private:   
    int m_Owner;  
    int m_Team;  
    int m_IDs[CAR_EXTRA_IDS];  
    vec2 m_Vel;  
    bool m_JumpPressed = false; 
    int m_ExitCooldown = 0;  
    int m_LastExitedPlayer = -1;  
    void CheckAndHandleSlope(); 
    int m_Health = 10;        
    int m_MaxHealth = 10;  
    bool m_IsExploding = false;      
    int m_ExplodeCountdown = 0;         
    int m_ExplodeStartTick = 0;          
    bool GetNearestAirPosCar(vec2 Pos, vec2 *pOutPos);
  
public:  
    CCar(CGameWorld *pGameWorld, vec2 Pos, int Team = -1);  
    ~CCar();  
  
    virtual void Tick() override;  
    virtual void Snap(int SnappingClient) override;  
    virtual void Reset() override;  
    void ExitVehicle(CCharacter *pChr); 
  
    int GetHealth() { return m_Health; }  
    int GetOwner() { return m_Owner; }  
    int GetTeam() { return m_Team; }  

    int GetHealth() const { return m_Health; }  
    void TakeDamage(int Damage);  
    void Explode();  
    void SendHealthBroadcast();
    void CheckZombieCollision() ;
    void VehicleMoveBox(vec2 *pInoutPos, vec2 *pInoutVel, vec2 Size, vec2 Elasticity);  
    bool VehicleTestBox(vec2 Pos, vec2 Size) ;
    bool IsExploding() const { return m_IsExploding; }  
    void StartExplodeCountdown();
};