#pragma once

namespace GTS {

	// Live parameters of an in-flight Phenome/Modifier ramp (see EmotionManager).
	// The running TaskManager task re-reads this every tick instead of
	// capturing it once, so a later call targeting the same index can just
	// overwrite it - the task picks up the new StartValue/Target on its next
	// tick and continues smoothly from wherever the value actually is, rather
	// than snapping back to 0 first.
	struct EmotionRampState {
		double StartTime  = 0.0;
		float  StartValue = 0.0f;
		float  Target     = 0.0f;
		float  MfgSpeed   = 1.0f; // the caller-supplied halflife/speed knob (AdjustFacialExpression's phenome_halflife/modifier_speed)
	};

	struct StaminaDrainEstimate {
		// Output, read by the status bar icon
		float protectionSecondsLeft = 0.0f;
		float protectionPercent     = 0.0f;

		// Working state
		double anchorTime = -1.0;  // game time when the current window started, -1 = no window yet
		float  spent      = 0.0f;  // stamina spent by the protection since anchorTime
		float  perSec     = 0.0f;  // stamina points per second
	};

	struct TransientActorData {

		float BaseHeight = 0.0f;
		float SMTBonusDuration = 0.0f;
		float SMTPenaltyDuration = 0.0f;
		float CarryWeightBoost = 0.0f;
		float HealthBoost = 0.0f;
		float FallTimer = 1.0f;
		float HugAnimationSpeed = 1.0f;
		float ThrowSpeed = 0.0f;
		float PotionMaxSize = 0.0f;
		float ButtCrushMaxSize = 0.0f;
		float ButtCrushStartScale = 0.0f;
		float SizeVulnerability = 0.0f;
		float PushForce = 1.0f;
		float OtherScales = 1.0f;
		float VoreRecordedScale = 1.0f;
		float WorldFOVDefault = 0.0f;
		float FPFOVDefault = 0.0f;
		float ButtCrushGrowthAmount = 0.0f;
		float MovementSlowdown = 1.0f;
		float ShrinkResistance = 0.0f;
		float MightValue = 0.0f;
		float ShrinkTicks = 0.0f;
		float ShrinkTicksCalamity = 0.0f;
		float PerkBonusSpeed = 1.0f;
		float PerkLifeForceStolen = 0.0f;
		float ClothRipLastScale = -1.0f;
		float ClothRipOffset = -1.0f;
		float ShrinkUntil = 0.0f;
		float BreastSizeBuff = 0.0f;
		float CollossalGrowthSizeBonus = 1.0f;
		float OverkillSizeBonus = 0.0f;
		float FootVelocity_R = 0.0f;
		float FootVelocity_L = 0.0f;
		float HandVelocity_R = 0.0f;
		float HandVelocity_L = 0.0f;

		float CurrentBreastsScale = 0.0f;
		float CurrentBellyScale = 0.0f;
		float BreastsTransitionTime = 0.0f;
		float BellyTransitionTime = 0.0f;

		float ShrinkWeakness = 0.0f;


		int Stacks_Perk_CataclysmicStomp = 0;
		int Stacks_Perk_LifeForce = 0;
		int Stacks_Task_ID = 0;
		
		int VoreCurrentlyAbsorbingCount = 0;
		int CrushSound_Calc_CrushedTinies = 0;

		bool ThrowWasThrown = false;
		bool CanDoVore = true;
		bool CanBeCrushed = true;
		bool CanBeVored = true;
		bool BeingHeld = false;
		bool BetweenBreasts = false;
		bool AboutToBeEaten = false;
		bool DragonWasEaten = false;
		bool BeingFootGrinded = false;
		bool SMTReachedMaxSpeed = false;
		bool OverrideCamera = false;
		bool WasReanimated = false;
		bool FPCrawling = false;
		bool FPProning = false;
		// Protect Tinies
		bool ProtectionEnabled = false;
		StaminaDrainEstimate ProtectionDrain;
		// 
		bool GrowthPotion = false;
		bool DevourmentDevoured = false;
		bool DevourmentEaten = false;
		bool WasSneaking = false;
		bool ImmuneToBreastOneShot = true;
		bool IsSlowGrowing = false;
		bool TemporaryDamageImmunity = false;
		bool ReattachingTiny = false;
		bool KissVoring = false;
		bool TinyCalamityActive = false;

		// Which Phenome/Modifier indices currently have an active ramp task
		// running on them (see EmotionManager) - tracked per-index so multiple
		// different facial emotions can blend on the same actor at once, and
		// only clash if two calls target the exact same index.
		std::set<std::uint32_t> BusyEmotionPhenomes;
		std::set<std::uint32_t> BusyEmotionModifiers;

		// Current ramp target/origin per index - see EmotionRampState above.
		std::unordered_map<std::uint32_t, EmotionRampState> PhenomeRamps;
		std::unordered_map<std::uint32_t, EmotionRampState> ModifierRamps;

		bool AutoAim_T1 = false;
		bool AutoAim_T2 = false;
		bool AutoAim_T3 = false;
		bool AutoAim_T4 = false;

		float TinyCalamity_StartingDuration = 0.0f;
		float TinyCalamity_SecondsPassed = 0.0f;
		float TinyCalamity_PowerLevel = 1.0f;
		float EscapingActionProgress = 0.0f;
		bool EscapingInteraction = false;

		NiPoint3 BoundingBoxCache = { 0.0f, 0.0f, 0.0f };

		NiPoint3 POSCurrentLegL = { 0.0f, 0.0f, 0.0f };
		NiPoint3 POSCurrentLegR = { 0.0f, 0.0f, 0.0f };
		NiPoint3 POSCurrentHandL = { 0.0f, 0.0f, 0.0f };
		NiPoint3 POSCurrentHandR = { 0.0f, 0.0f, 0.0f };

		NiPoint3 POSLastLegL = { 0.0f, 0.0f, 0.0f };
		NiPoint3 POSLastLegR = { 0.0f, 0.0f, 0.0f };
		NiPoint3 POSLastHandL = { 0.0f, 0.0f, 0.0f };
		NiPoint3 POSLastHandR = { 0.0f, 0.0f, 0.0f };

		NiPoint3 FootTramplePOS = {0.0f, 0.0f, 0.0f};

		Actor* IsInControl = nullptr;

		TESObjectREFR* DisableColissionWith = nullptr;
		TESObjectREFR* ThrowOffender = nullptr;

		AttachToNode AttachmentNode = AttachToNode::None;
		BusyFoot FootInUse = BusyFoot::None;

		Timer GameModeIntervalTimer = Timer(0);
		Timer ActionTimer = Timer(0);
		Timer BlockMovementTimer = Timer(0);
		Timer DelayedShrinkTimer = Timer(10);

		std::vector<Actor*> shrinkies;
		std::vector<Actor*> toSandwich;

		//FootwearInformation FootwearInfo;

		float fRecordedFurnScale = 1.0f;
		bool bIsUsingFurniture = false;
		bool IsBeingSizeDamaged = false;
		float LastAppliedBreastsScale = 0.0f;
		float LastAppliedBellyScale = 0.0f;

		std::vector<hkVector4> cachedConvexVerticesShape;
		AimOutcome lastAimOutcome;

		explicit TransientActorData(Actor* a_Actor) {
			const auto _BoundValues = get_bound_values(a_Actor);
			const auto _Scale = get_scale(a_Actor);

			BaseHeight = GameUnitToMeter(_BoundValues[2] * _Scale);
			BoundingBoxCache = _BoundValues;
		} 
	};
}