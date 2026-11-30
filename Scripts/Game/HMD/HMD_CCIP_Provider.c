/*
Helmet Mounted Display Mod for the Combined Special Warfare Group
Author: Roman Alexander "Trojan" Löwe
*/

class HMD_BallisticProfile : Managed
{
	bool isRocket;
	float initSpeed;
	float parentSpeedMultiplier = 1.0;
	float thrustInitTime;
	float thrustTime;
	float thrustForce;
	float mass;
	float forwardAirFriction;
	float airDrag;
	float distanceEnableGravitation;
	float gravity = 9.81;

	//------------------------------------------------------------------------------------------------
	HMD_BallisticProfile CreateScaledCopy(float speedCoef)
	{
		HMD_BallisticProfile copy = new HMD_BallisticProfile();
		copy.isRocket = isRocket;
		copy.initSpeed = initSpeed * speedCoef;
		copy.parentSpeedMultiplier = parentSpeedMultiplier;
		copy.thrustInitTime = thrustInitTime;
		copy.thrustTime = thrustTime;
		copy.thrustForce = thrustForce;
		copy.mass = mass;
		copy.forwardAirFriction = forwardAirFriction;
		copy.airDrag = airDrag;
		copy.distanceEnableGravitation = distanceEnableGravitation;
		copy.gravity = gravity;
		return copy;
	}
}

class HMD_CCIP_Provider : HMD_TargetProvider
{
	protected static const string SOURCE = "CCIP";
	protected static const string SOURCE_DOT = "CCIP_DOT";
	protected static const ResourceName CCIP_ICON_TEXTURE = "{67B3A6DC2D712B52}UI/Textures/Icons/icons_mapMarkersUI-glow.imageset";
	protected static const string CCIP_ICON_QUAD = "point-special-2";
	protected static const ResourceName CCIP_DOT_TEXTURE = "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset";
	protected static const string CCIP_DOT_QUAD = "dot";
	protected static int s_iNextLogMs;
	protected ref map<string, ref HMD_BallisticProfile> m_mProfileCache = new map<string, ref HMD_BallisticProfile>();
	protected ref set<string> m_sInspectedResources = new set<string>();

	//------------------------------------------------------------------------------------------------
	override void GetTargets(notnull IEntity vehicle, notnull array<ref HMD_Target> outTargets)
	{
		BaseWorld world = vehicle.GetWorld();
		array<BaseWeaponComponent> activeWeapons = {};
		array<WeaponSlotComponent> activeSlots = {};
		FindActiveHelicopterWeapons(vehicle, activeWeapons, activeSlots);

		int targetCount = 0;
		string summary = "<none>";

		for (int i = 0; i < activeWeapons.Count(); i++)
		{
			BaseWeaponComponent wpn = activeWeapons[i];
			if (!wpn)
				continue;

			WeaponSlotComponent slot;
			int slotIdx = -1;
			if (i < activeSlots.Count() && activeSlots[i])
			{
				slot = activeSlots[i];
				slotIdx = slot.GetWeaponSlotIndex();
			}

			string label = ResolveWeaponLabel(wpn, slot);

			if (summary == "<none>")
				summary = "";
			else
				summary += " + ";

			summary += string.Format("%1[s%2]", label, slotIdx);

			BaseMuzzleComponent muzzle = wpn.GetCurrentMuzzle();
			if (!muzzle || !world)
				continue;

			vector mat[4];
			if (!GetMuzzleWorldMatrix(wpn, muzzle, mat))
				continue;

			HMD_BallisticProfile profile = ResolveBallisticProfile(wpn, muzzle);
			vector impactPos;
			if (!ComputeBallisticImpact(world, vehicle, mat[3], mat[2], profile, impactPos))
				continue;

			// 1. Original CCIP marker (blinking, with label)
			HMD_Target ccipTarget = new HMD_Target();
			ccipTarget.vectorPosition = impactPos;
			ccipTarget.targetSource = SOURCE;
			ccipTarget.targetKind = HMD_ETargetKind.CCIP;
			ccipTarget.codeMatched = true;
			ccipTarget.isPrimary = (targetCount == 0);
			ccipTarget.labelName = label;
			ccipTarget.iconTexture = CCIP_ICON_TEXTURE;
			ccipTarget.iconQuad = CCIP_ICON_QUAD;

			outTargets.Insert(ccipTarget);

			// 2. Static red dot marker (non-blinking, no label)
			HMD_Target ccipDot = new HMD_Target();
			ccipDot.vectorPosition = impactPos;
			ccipDot.targetSource = SOURCE_DOT;
			ccipDot.targetKind = HMD_ETargetKind.CCIP;
			ccipDot.codeMatched = false;
			ccipDot.isPrimary = false;
			ccipDot.labelName = "";
			ccipDot.iconTexture = CCIP_DOT_TEXTURE;
			ccipDot.iconQuad = CCIP_DOT_QUAD;
			ccipDot.color = new Color(1.0, 0.15, 0.15, 1.0);
			ccipDot.tintIcon = true;

			outTargets.Insert(ccipDot);
			targetCount++;
		}

		int now = System.GetTickCount();
		if (now >= s_iNextLogMs)
		{
			s_iNextLogMs = now + 5000;
			Print(string.Format("[CSWG_HMD_CCIP] count=%1 active=%2 targets=%3",
				activeWeapons.Count(), summary, targetCount), LogLevel.NORMAL);
			LogActiveWeaponsBallistics(activeWeapons, activeSlots);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FindActiveHelicopterWeapons(notnull IEntity vehicle, notnull array<BaseWeaponComponent> outWeapons, notnull array<WeaponSlotComponent> outSlots)
	{
		outWeapons.Clear();
		outSlots.Clear();

		SCR_FireModeManagerComponent fireModeMgr = FindFireModeManager(vehicle);
		if (!fireModeMgr)
			return;

		array<int> selectedIndices = {};
		fireModeMgr.GetCurrentWeaponIndices(selectedIndices);
		if (selectedIndices.IsEmpty())
			return;

		array<int> effectiveIndices = {};
		string vehName = vehicle.GetName();
		for (int s = 0; s < selectedIndices.Count(); s++)
		{
			int rawIdx = selectedIndices[s];
			int mappedIdx = rawIdx;

			// SOAR_Black_DAP1 meldet innere Waffenstationen als 0/1 statt Slot-Index 4/5
			if (vehName == "SOAR_Black_DAP1")
			{
				if (rawIdx == 0)
					mappedIdx = 4;
				else if (rawIdx == 1)
					mappedIdx = 5;
			}

			if (!effectiveIndices.Contains(mappedIdx))
				effectiveIndices.Insert(mappedIdx);
		}

		array<WeaponSlotComponent> slots = {};
		CollectWeaponSlots(fireModeMgr.GetOwner(), slots);

		foreach (WeaponSlotComponent slot : slots)
		{
			if (!slot)
				continue;

			int slotIdx = slot.GetWeaponSlotIndex();
			if (!effectiveIndices.Contains(slotIdx))
				continue;

			IEntity wpnEntity = slot.GetWeaponEntity();
			if (!wpnEntity)
				continue;

			BaseWeaponComponent wpnComp = BaseWeaponComponent.Cast(wpnEntity.FindComponent(BaseWeaponComponent));
			if (!wpnComp)
				continue;

			outWeapons.Insert(wpnComp);
			outSlots.Insert(slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected string ResolveWeaponLabel(notnull BaseWeaponComponent weapon, WeaponSlotComponent slot)
	{
		if (weapon.GetUIInfo() && !weapon.GetUIInfo().GetName().IsEmpty())
			return weapon.GetUIInfo().GetName();

		BaseMuzzleComponent muzzle = weapon.GetCurrentMuzzle();
		if (muzzle && muzzle.GetUIInfo() && !muzzle.GetUIInfo().GetName().IsEmpty())
			return muzzle.GetUIInfo().GetName();

		if (slot && slot.GetUIInfo() && !slot.GetUIInfo().GetName().IsEmpty())
			return slot.GetUIInfo().GetName();

		IEntity owner = weapon.GetOwner();
		if (owner)
		{
			if (!owner.GetName().IsEmpty())
				return owner.GetName();

			if (owner.GetPrefabData() && !owner.GetPrefabData().GetPrefabName().IsEmpty())
				return owner.GetPrefabData().GetPrefabName();
		}

		return weapon.Type().ToString();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_FireModeManagerComponent FindFireModeManager(IEntity root)
	{
		if (!root)
			return null;

		SCR_FireModeManagerComponent mgr = SCR_FireModeManagerComponent.Cast(
			root.FindComponent(SCR_FireModeManagerComponent));
		if (mgr)
			return mgr;

		IEntity child = root.GetChildren();
		while (child)
		{
			SCR_FireModeManagerComponent found = FindFireModeManager(child);
			if (found)
				return found;
			child = child.GetSibling();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectWeaponSlots(IEntity root, notnull array<WeaponSlotComponent> outSlots)
	{
		if (!root)
			return;

		BaseWeaponManagerComponent wpnMgr = BaseWeaponManagerComponent.Cast(
			root.FindComponent(BaseWeaponManagerComponent));
		if (wpnMgr)
		{
			array<WeaponSlotComponent> mgrSlots = {};
			wpnMgr.GetWeaponsSlots(mgrSlots);
			foreach (WeaponSlotComponent s : mgrSlots)
			{
				if (s && !outSlots.Contains(s))
					outSlots.Insert(s);
			}
		}

		IEntity child = root.GetChildren();
		while (child)
		{
			CollectWeaponSlots(child, outSlots);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected string ResolveAmmoResourcePath(notnull BaseMuzzleComponent muzzle)
	{
		SCR_RocketEjectorMuzzleComponent rocketMuzzle = SCR_RocketEjectorMuzzleComponent.Cast(muzzle);
		if (rocketMuzzle)
		{
			ResourceName rocketPrefab = rocketMuzzle.GetDefaultRocketPrefab();
			if (!rocketPrefab.IsEmpty())
				return rocketPrefab;
		}

		return muzzle.GetDefaultMagazineOrProjectileName();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsRocketMuzzle(notnull BaseMuzzleComponent muzzle, string resPath)
	{
		if (RocketEjectorMuzzleComponent.Cast(muzzle))
			return true;

		string lower = resPath;
		lower.ToLower();
		if (lower.Contains("rocket") || lower.Contains("hydra") || lower.Contains("pod"))
			return true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void LogActiveWeaponsBallistics(notnull array<BaseWeaponComponent> activeWeapons, notnull array<WeaponSlotComponent> activeSlots)
	{
		for (int i = 0; i < activeWeapons.Count(); i++)
		{
			BaseWeaponComponent wpn = activeWeapons[i];
			if (!wpn)
				continue;

			WeaponSlotComponent slot;
			int slotIdx = -1;
			if (i < activeSlots.Count() && activeSlots[i])
			{
				slot = activeSlots[i];
				slotIdx = slot.GetWeaponSlotIndex();
			}

			BaseMuzzleComponent muzzle = wpn.GetCurrentMuzzle();
			string muzzleInfo = "<no muzzle>";
			string projName = "<none>";
			string muzzleType = "<none>";
			string fireModeType = "<none>";
			string ownerPrefab = "<none>";
			float speedCoef = 1.0;
			vector pos = vector.Zero;
			vector dir = vector.Forward;

			IEntity wpnOwner = wpn.GetOwner();
			if (wpnOwner && wpnOwner.GetPrefabData())
				ownerPrefab = wpnOwner.GetPrefabData().GetPrefabName();

			if (muzzle)
			{
				muzzleType = muzzle.Type().ToString();
				speedCoef = muzzle.GetBulletInitSpeedCoef();
				muzzleInfo = string.Format("ammo=%1/%2 coef=%3", muzzle.GetAmmoCount(), muzzle.GetMaxAmmoCount(), speedCoef);
				projName = ResolveAmmoResourcePath(muzzle);

				BaseFireMode fm = muzzle.GetCurrentFireMode();
				if (fm)
					fireModeType = fm.Type().ToString();

				vector mat[4];
				if (GetMuzzleWorldMatrix(wpn, muzzle, mat))
				{
					pos = mat[3];
					dir = mat[2];
				}
			}

			Print(string.Format("[CSWG_HMD_CCIP][ball] s%1 %2 wpnType=%3 muzzleType=%4 fmType=%5 pos=%6 dir=%7",
				slotIdx, muzzleInfo, wpn.Type().ToString(), muzzleType, fireModeType, pos, dir), LogLevel.NORMAL);

			Print(string.Format("[CSWG_HMD_CCIP][res] s%1 ownerPrefab='%2' ammoRes='%3'",
				slotIdx, ownerPrefab, projName), LogLevel.NORMAL);

			InspectResourceOnce(slotIdx, "owner", ownerPrefab);
			InspectResourceOnce(slotIdx, "ammo", projName);

			if (muzzle)
			{
				HMD_BallisticProfile p = ResolveBallisticProfile(wpn, muzzle);
				string partA = string.Format("[CSWG_HMD_CCIP][prof] s%1 rocket=%2 v0=%3 parentMult=%4 tInit=%5 tBurn=%6",
					slotIdx, p.isRocket, p.initSpeed, p.parentSpeedMultiplier, p.thrustInitTime, p.thrustTime);
				string partB = string.Format(" thrust=%1 mass=%2 drag=%3 fwdFric=%4 distGrav=%5 g=%6",
					p.thrustForce, p.mass, p.airDrag, p.forwardAirFriction, p.distanceEnableGravitation, p.gravity);
				Print(partA + partB, LogLevel.NORMAL);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void InspectResourceOnce(int slotIdx, string tag, string resPath)
	{
		if (resPath.IsEmpty() || m_sInspectedResources.Contains(resPath))
			return;

		m_sInspectedResources.Insert(resPath);

		Resource holder = Resource.Load(resPath);
		if (!holder || !holder.IsValid())
		{
			Print(string.Format("[CSWG_HMD_CCIP][inspect] s%1 %2 invalid resource '%3'", slotIdx, tag, resPath), LogLevel.NORMAL);
			return;
		}

		BaseResourceObject resObj = holder.GetResource();
		if (!resObj)
			return;

		IEntitySource src = resObj.ToEntitySource();
		if (!src)
		{
			Print(string.Format("[CSWG_HMD_CCIP][inspect] s%1 %2 path='%3' (no IEntitySource)", slotIdx, tag, resPath), LogLevel.NORMAL);
			return;
		}

		string compList = "";
		int compCount = src.GetComponentCount();
		for (int c = 0; c < compCount; c++)
		{
			IEntityComponentSource compSrc = src.GetComponent(c);
			if (!compSrc)
				continue;

			if (!compList.IsEmpty())
				compList += ", ";

			compList += compSrc.GetClassName();
			InspectContainerVars(slotIdx, tag + ":" + compSrc.GetClassName(), compSrc);
		}

		Print(string.Format("[CSWG_HMD_CCIP][inspect] s%1 %2 class=%3 comps=[%4]",
			slotIdx, tag, src.GetClassName(), compList), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected void InspectContainerVars(int slotIdx, string scope, notnull BaseContainer container)
	{
		string allVars = "";
		int varCount = container.GetNumVars();
		for (int v = 0; v < varCount; v++)
		{
			if (!allVars.IsEmpty())
				allVars += ", ";

			allVars += container.GetVarName(v);
		}

		if (!allVars.IsEmpty())
		{
			Print(string.Format("[CSWG_HMD_CCIP][vars] s%1 %2 -> %3", slotIdx, scope, allVars), LogLevel.NORMAL);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool GetMuzzleWorldMatrix(notnull BaseWeaponComponent wpn, notnull BaseMuzzleComponent muzzle, out vector outMat[4])
	{
		IEntity muzzleOwner = muzzle.GetOwner();
		if (muzzleOwner)
		{
			muzzleOwner.GetWorldTransform(outMat);
			return true;
		}

		IEntity wpnOwner = wpn.GetOwner();
		if (wpnOwner)
		{
			wpnOwner.GetWorldTransform(outMat);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected HMD_BallisticProfile ResolveBallisticProfile(notnull BaseWeaponComponent wpn, notnull BaseMuzzleComponent muzzle)
	{
		float speedCoef = muzzle.GetBulletInitSpeedCoef();
		if (speedCoef <= 0)
			speedCoef = 1.0;

		string resPath = ResolveAmmoResourcePath(muzzle);
		bool rocket = IsRocketMuzzle(muzzle, resPath);

		HMD_BallisticProfile cached;
		if (!resPath.IsEmpty() && m_mProfileCache.Find(resPath, cached))
			return cached.CreateScaledCopy(speedCoef);

		HMD_BallisticProfile baseProfile = new HMD_BallisticProfile();
		baseProfile.isRocket = rocket;
		if (!rocket)
			baseProfile.initSpeed = 880.0;

		if (!resPath.IsEmpty())
		{
			ExtractProfileFromResource(resPath, baseProfile);
			m_mProfileCache.Set(resPath, baseProfile);
		}

		return baseProfile.CreateScaledCopy(speedCoef);
	}

	//------------------------------------------------------------------------------------------------
	protected void ExtractProfileFromResource(string resPath, notnull HMD_BallisticProfile outProfile, int depth = 0)
	{
		if (depth > 3 || resPath.IsEmpty())
			return;

		Resource holder = Resource.Load(resPath);
		if (!holder || !holder.IsValid())
			return;

		BaseResourceObject resObj = holder.GetResource();
		if (!resObj)
			return;

		IEntitySource src = resObj.ToEntitySource();
		if (!src)
			return;

		int compCount = src.GetComponentCount();
		for (int c = 0; c < compCount; c++)
		{
			IEntityComponentSource compSrc = src.GetComponent(c);
			if (!compSrc)
				continue;

			string cls = compSrc.GetClassName();
			if (cls == "MissileMoveComponent")
			{
				outProfile.isRocket = true;
				ReadFloatVar(compSrc, "InitSpeed", outProfile.initSpeed);
				ReadFloatVar(compSrc, "ParentSpeedMultiplier", outProfile.parentSpeedMultiplier);
				ReadFloatVar(compSrc, "ThrustInitTime", outProfile.thrustInitTime);
				ReadFloatVar(compSrc, "ThrustTime", outProfile.thrustTime);
				ReadFloatVar(compSrc, "ThrustForce", outProfile.thrustForce);
				ReadFloatVar(compSrc, "Mass", outProfile.mass);
				ReadFloatVar(compSrc, "ForwardAirFriction", outProfile.forwardAirFriction);
				ReadFloatVar(compSrc, "AirDrag", outProfile.airDrag);
				ReadFloatVar(compSrc, "DistanceEnableGravitation", outProfile.distanceEnableGravitation);
				ScanSubResources(compSrc, outProfile, depth + 1);
			}
			else if (cls == "RigidBody")
			{
				ReadFloatVar(compSrc, "Gravity", outProfile.gravity);
				if (outProfile.mass <= 0)
					ReadFloatVar(compSrc, "Mass", outProfile.mass);
			}
			else if (cls == "MagazineComponent")
			{
				ScanSubResources(compSrc, outProfile, depth + 1);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool ReadFloatVar(notnull BaseContainer container, string varName, out float outVal)
	{
		int idx = container.GetVarIndex(varName);
		if (idx < 0)
			return false;

		DataVarType t = container.GetDataVarType(idx);
		if (t == DataVarType.SCALAR)
			return container.Get(varName, outVal);

		if (t == DataVarType.INTEGER)
		{
			int iVal;
			if (container.Get(varName, iVal))
			{
				outVal = iVal;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void ScanSubResources(notnull BaseContainer container, notnull HMD_BallisticProfile outProfile, int depth)
	{
		if (depth > 3)
			return;

		int varCount = container.GetNumVars();
		for (int v = 0; v < varCount; v++)
		{
			string varName = container.GetVarName(v);
			DataVarType t = container.GetDataVarType(v);

			if (t == DataVarType.RESOURCE_NAME)
			{
				string subPath;
				if (container.Get(varName, subPath) && !subPath.IsEmpty())
					ExtractProfileFromResource(subPath, outProfile, depth + 1);
			}
			else if (t == DataVarType.OBJECT)
			{
				BaseContainer subObj = container.GetObject(varName);
				if (subObj)
					ScanSubResources(subObj, outProfile, depth + 1);
			}
			else if (t == DataVarType.OBJECT_ARRAY)
			{
				BaseContainerList list = container.GetObjectArray(varName);
				if (list)
				{
					for (int i = 0; i < list.Count(); i++)
					{
						BaseContainer item = list.Get(i);
						if (item)
							ScanSubResources(item, outProfile, depth + 1);
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool ComputeBallisticImpact(notnull BaseWorld world, IEntity vehicle, vector startPos, vector muzzleDir, notnull HMD_BallisticProfile profile, out vector outImpactPos)
	{
		outImpactPos = vector.Zero;

		vector dir = muzzleDir.Normalized();
		vector vel = dir * profile.initSpeed;

		if (vehicle && vehicle.GetPhysics())
		{
			vector vehVel = vehicle.GetPhysics().GetVelocity();
			if (profile.isRocket)
				vel += vehVel * profile.parentSpeedMultiplier;
			else
				vel += vehVel;
		}

		const float STEP_DT = 0.02;
		const int MAX_STEPS = 250; // bis 5.0 s Flugzeit

		vector currentPos = startPos;
		float elapsed = 0;
		float traveled = 0;

		TraceParam trace = new TraceParam();
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.Exclude = vehicle;

		for (int step = 0; step < MAX_STEPS; step++)
		{
			if (profile.isRocket && profile.mass > 0 && profile.thrustForce > 0)
			{
				float thrustEnd = profile.thrustInitTime + profile.thrustTime;
				if (elapsed >= profile.thrustInitTime && elapsed <= thrustEnd)
				{
					float accel = profile.thrustForce / profile.mass;
					vel += dir * (accel * STEP_DT);
				}
			}

			float speed = vel.Length();
			if (speed > 0.001)
			{
				float dragCoeff = profile.forwardAirFriction;
				if (dragCoeff <= 0)
					dragCoeff = profile.airDrag;

				if (dragCoeff > 0)
				{
					float decel = dragCoeff * speed * speed;
					if (profile.mass > 0)
						decel = decel / profile.mass;

					float newSpeed = Math.Max(0.0, speed - decel * STEP_DT);
					vel = vel * (newSpeed / speed);
				}
			}

			if (traveled >= profile.distanceEnableGravitation)
				vel[1] = vel[1] - profile.gravity * STEP_DT;

			vector stepDelta = vel * STEP_DT;
			vector nextPos = currentPos + stepDelta;

			trace.Start = currentPos;
			trace.End = nextPos;

			float hitFraction = world.TraceMove(trace, null);
			if (hitFraction < 1.0)
			{
				outImpactPos = vector.Lerp(currentPos, nextPos, hitFraction);
				return true;
			}

			traveled += stepDelta.Length();
			currentPos = nextPos;
			elapsed += STEP_DT;
		}

		return false;
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController
{
	override protected void OnInit(IEntity owner)
	{
		super.OnInit(owner);
		HMD_TargetRegistry.Register(new HMD_CCIP_Provider());
	}
}