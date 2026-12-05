modded class DDGF_FlightDeckComponent
{
	protected static const ResourceName CSWG_SERVICE_PREFAB = "{FA3BF59B82BF106B}Prefabs/Systems/SupportStations/HeliSupportStation.et";
	protected IEntity m_CSWG_ServiceAnchor;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (Replication.IsServer())
			GetGame().GetCallqueue().CallLater(CSWG_SpawnServiceOnPad, 500, false, owner);
	}

	protected void CSWG_SpawnServiceOnPad(IEntity owner)
	{
		if (!owner || owner.IsDeleted() || m_CSWG_ServiceAnchor)
			return;

		Resource prefab = Resource.Load(CSWG_SERVICE_PREFAB);
		if (!prefab || !prefab.IsValid())
		{
			Print("[CSWG_Deck] Konnte Prefab nicht laden.", LogLevel.ERROR);
			return;
		}

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		vector targetWorld = owner.CoordToParent(SPAWN_ORIGIN);

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		owner.GetWorldTransform(params.Transform);
		params.Transform[3] = targetWorld;

		m_CSWG_ServiceAnchor = GetGame().SpawnEntityPrefab(prefab, world, params);
		if (!m_CSWG_ServiceAnchor)
			return;

		owner.AddChild(m_CSWG_ServiceAnchor, -1, EAddChildFlags.AUTO_TRANSFORM);

		vector localMat[4];
		Math3D.MatrixIdentity4(localMat);
		localMat[3] = SPAWN_ORIGIN;
		m_CSWG_ServiceAnchor.SetLocalTransform(localMat);

		vector actualLocal[4];
		m_CSWG_ServiceAnchor.GetLocalTransform(actualLocal);

		Print(string.Format("[CSWG_Deck] Anchor=%1 | LocalOrigin=%2 | TargetLocal=%3 | WorldPos=%4 | TargetWorld=%5 | Owner=%6 | OwnerParent=%7",
			m_CSWG_ServiceAnchor, actualLocal[3], SPAWN_ORIGIN, m_CSWG_ServiceAnchor.GetOrigin(), targetWorld, owner, owner.GetParent()), LogLevel.NORMAL);
	}
}