#pragma once

#include <Poseidon/World/Entities/Vehicles/Vehicle.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/Lights.hpp>

#include <Poseidon/World/Entities/Weapons/Weapons.hpp>
#include <Poseidon/Graphics/Rendering/Effects/Smokes.hpp>


namespace Poseidon
{
class Shot: public Vehicle
{
	typedef Vehicle base;

	protected:
	OLink<EntityAI> _parent;
	Ref<IWave> _sound;
	float _timeToLive;

	public:
	Shot( EntityAI *parent, const AmmoType *type );
	void SetParent( EntityAI *parent );

	const AmmoType *Type() const
	{
		return static_cast<const AmmoType *>(GetNonAIType());
	}

	bool OcclusionFire() const override {return false;}
	bool OcclusionView() const override {return false;}

	#ifdef NDEBUG
		bool Invisible() const override;
	#endif
	float VisibleSize() const override {return 0;}
	void Sound( bool inside, float deltaT ) override;
	void UnloadSound() override;

	float Rigid() const override {return 0;}

	EntityAI *GetOwner() const;
	
	LSError Serialize(ParamArchive &ar) override;

	NetworkMessageType GetNMType(NetworkMessageClass cls) const override;
	static NetworkMessageFormat &CreateFormat
	(
		NetworkMessageClass cls,
		NetworkMessageFormat &format
	);
	static Shot *CreateObject(NetworkMessageContext &ctx);
	TMError TransferMsg(NetworkMessageContext &ctx) override;
	float CalculateError(NetworkMessageContext &ctx) override;
	float GetMaxPredictionTime(NetworkMessageContext &ctx) const override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR
};

class TimeBomb : public Shot
{
	typedef Shot base;

public:
	TimeBomb( EntityAI *parent, const AmmoType *type );
	void Simulate( float deltaT, SimulationImportance prec ) override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR
};

class PipeBomb : public Shot
{
	typedef Shot base;

protected:
	bool _explosion;

public:
	PipeBomb( EntityAI *parent, const AmmoType *type );
	void Simulate( float deltaT, SimulationImportance prec ) override;

	void Explode() {_explosion = true;}
	void SetTimer(float ttl = 20) {_timeToLive = ttl;}
	float GetTimer() const {return _timeToLive;}

	USE_CASTING(base)
	USE_FAST_ALLOCATOR
};

class Mine : public Shot
{
	typedef Shot base;

protected:
	bool _active;

public:
	Mine( EntityAI *parent, const AmmoType *type );
	void Simulate( float deltaT, SimulationImportance prec ) override;

	bool IsActive() const {return _active;}
	void SetActive(bool active) {_active = active;}

	LSError Serialize(ParamArchive &ar) override;

	NetworkMessageType GetNMType(NetworkMessageClass cls) const override;
	static NetworkMessageFormat &CreateFormat
	(
		NetworkMessageClass cls,
		NetworkMessageFormat &format
	);
	TMError TransferMsg(NetworkMessageContext &ctx) override;
	float CalculateError(NetworkMessageContext &ctx) override;
	
	USE_CASTING(base)
	USE_FAST_ALLOCATOR
};

class ShotShell: public Shot
{
	typedef Shot base;

protected:
	float _airFriction;
	float _initDelay;
	
	float _coefGravity;

    // (UD) where it struck in the step that set _delete (the ground or the first
    // solid object), for a tracer's dash (ShotBullet, POSEIDON_XP_FIRESPREAD_TRACER)
    Vector3 _hitPos = VZero;
    bool _hitSet = false;

public:
	ShotShell( EntityAI *parent, const AmmoType *type );
	void Simulate( float deltaT, SimulationImportance prec ) override;
	bool Invisible() const override;
	void Sound( bool inside, float deltaT ) override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR
};

class ShotBullet: public ShotShell
{
	typedef ShotShell base;

	Vector3 _beg,_end; // world space line

	public:
	// A bullet's life from the muzzle (s; the stock's, whatever the config says)
	static constexpr float kLifeSec = 3.0f;
	ShotBullet( EntityAI *parent, const AmmoType *type );
	// (UD fire lane) the seconds since it left the muzzle (a tracer's trace burns out)
	float FlightSec() const {return kLifeSec - _timeToLive;}
	// (UD fire lane) a belt's tracer: marked as it was fired, one in five of a
	// machine gun belt's rounds per shooter (FireIgnite.hpp TracerInBelt), while
	// the fire lane's ignitions or POSEIDON_XP_FIRESPREAD_TRACER are on
	bool IsTracer() const {return _tracer;}

	float GetMass() const override {return 0.05;}
	float GetInvMass() const override {return 1.0/0.05;}

	void Simulate( float deltaT, SimulationImportance prec ) override;
	void Sound( bool inside, float deltaT ) override;
	void UnloadSound() override{}

	void StartFrame() override;
	bool Invisible() const override {return false;}

	int PassNum( int lod ) override;

	void DoDraw( int level, ClipFlags clipFlags, const FrameBase &pos );
	void Draw( int level, ClipFlags clipFlags, const FrameBase &pos ) override;
	#if ALPHA_SPLIT
	void DrawAlpha( int level, ClipFlags clipFlags, const FrameBase &pos );
	#endif

	void SetBeg( Vector3Val beg );
	void SetEnd( Vector3Val end );

	bool IsAnimated( int level ) const override;
	bool IsAnimatedShadow( int level ) const override;
	void Animate( int level ) override;
	void Deanimate( int level ) override;

	void AnimatedMinMax( int level, Vector3 *minMax ) override;
	void AnimatedBSphere( int level, Vector3 &bCenter, float &bRadius, bool isAnimated ) override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR

  private:
    lighting::CombatLightHandle _tracerLight; // a visible tracer's combat light (CombatLights.hpp)
    // (UD, POSEIDON_XP_FIRESPREAD_TRACER) a tracer belt's round drawn as the eye
    // sees it: a dash the path it flew in the last kTracerEyeSec, from the muzzle
    // (_muzzle) and, once it struck, on to the strike point until the dash has
    // run into it (_spent, _spentSec since the strike)
    void SetTracerDash();
    void DrawTracerDash(int level, ClipFlags clipFlags);
    // (UD fire lane) the share of its belt that are tracers (FireIgnite.hpp
    // RoundFireOf, 0: not a belt's); marked (_marked) at its first step
    void MarkTracer();
    // drawn as a ball round, nothing (POSEIDON_XP_FIRESPREAD_TRACER on, a belt's
    // round not marked a tracer)
    bool BallHidden() const { return _hideBall; }
    float _beltShare = 0.0f;
    bool _marked = false;
    bool _tracer = false;
    bool _hideBall = false;
    Vector3 _muzzle = VZero;
    bool _muzzleSet = false;
    bool _tracerRound = false;
    bool _spent = false;
    float _spentSec = 0.0f;
};

class Missile: public Shot
{
	typedef Shot base;

public:
	enum EngineState {Init,Thrust,Fly};
	enum LockState {Locked,Lost};

private:
	Ref<IWave> _soundEngine;

	CloudletSource _cloudlets;

	float _initTime,_thrustTime;

	Color _lightColor;
	Ref<LightPointOnVehicle> _light;

	float _thrust;
	EngineState _engine;
	LockState _lock;
	OLink<Object> _target;

	Vector3 _controlDirection;
	bool _controlDirectionSet;
	
	public:
	Missile
	(
		EntityAI *parent, const AmmoType *type, Object *target
	);
	~Missile() override;
	void Sound( bool inside, float deltaT ) override;
	void UnloadSound() override;

	void SetLight( ColorVal color );

	void Animate( int level ) override;
	void Deanimate( int level ) override;
	void Simulate( float deltaT, SimulationImportance prec ) override;
	void SetControlDirection( Vector3 dir );

	LSError Serialize(ParamArchive &ar) override;

	NetworkMessageType GetNMType(NetworkMessageClass cls) const override;
	float CalculateError(NetworkMessageContext &ctx) override;
	float GetMaxPredictionTime(NetworkMessageContext &ctx) const override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR

  private:
    lighting::CombatLightHandle _motorLight; // the motor's combat light while it thrusts
};

class IlluminatingShell: public ShotShell
{
	typedef ShotShell base;

protected:
	Color _lightColor;
	Ref<LightPointOnVehicle> _light;

public:
	IlluminatingShell( EntityAI *parent, const AmmoType *type );
	void Simulate( float deltaT, SimulationImportance prec ) override;

	void SetLight( ColorVal color );
	// (UD fire lane) the seconds it burns on (0 not yet lit or burnt out)
	float BurnLeftSec() const {return _light && _timeToLive > 0 ? _timeToLive : 0.0f;}

	NetworkMessageType GetNMType(NetworkMessageClass cls) const override;

	LSError Serialize(ParamArchive &ar) override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR

  protected:
    lighting::CombatLightHandle _flareLight; // the flare's combat light (CombatLights.hpp)
};

class SmokeShell: public ShotShell
{
	typedef ShotShell base;

protected:
	SmokeSource _smoke;
	bool _fireLanded = false; // (UD fire lane) its first touch of the ground told (firespread::NotifyShellLanded)

public:
	SmokeShell( EntityAI *parent, const AmmoType *type );
	void Simulate( float deltaT, SimulationImportance prec ) override;

	LSError Serialize(ParamArchive &ar) override;

	USE_CASTING(base)
	USE_FAST_ALLOCATOR
};

Shot *NewShot( EntityAI *parent, const AmmoType *type, Object *target );

}  // namespace Poseidon
