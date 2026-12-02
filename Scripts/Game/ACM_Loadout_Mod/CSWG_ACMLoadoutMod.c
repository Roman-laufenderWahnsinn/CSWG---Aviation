
/*
//------------------------------------------------------------------------------------------------
protected void CollectRearmActions(IEntity root, notnull array<ScriptedUserAction> outActions)
{
	if (!root)
		return;

	ActionsManagerComponent actionsMgr = ActionsManagerComponent.Cast(
		root.FindComponent(ActionsManagerComponent)
	);

	if (actionsMgr)
	{
		array<BaseUserAction> foundActions = {};
		actionsMgr.GetActionsList(foundActions);

		foreach (BaseUserAction baseAction : foundActions)
		{
			SOKA_RearmAction rearmAction = SOKA_RearmAction.Cast(baseAction);
			if (rearmAction)
				outActions.Insert(rearmAction);
		}
	}

	IEntity child = root.GetChildren();
	while (child)
	{
		CollectRearmActions(child, outActions);
		child = child.GetSibling();
	}
}
	//------------------------------------------------------------------------------------------------
void DebugFindHeliRearmActions(IEntity vehicle)
{
	IEntity root = SCR_EntityHelper.GetMainParent(vehicle, true);
	if (!root)
		root = vehicle;

	array<ScriptedUserAction> actions = {};
	CollectRearmActions(root, actions);

	PrintFormat("[HMD_Rearm] Heli=%1 | Gefundene Rearm-Actions=%2", root.GetName(), actions.Count());
	foreach (ScriptedUserAction act : actions)
	{
		if (!act)
			continue;

		IEntity owner = act.GetOwner();
		string ownerName = "<null>";
		if (owner)
			ownerName = owner.GetName();

		PrintFormat("[HMD_Rearm] -> ActionClass=%1 | Owner=%2 | ActionID=%3",
			act.Type().ToString(), ownerName, act.GetActionID());
			DisableHeliRearmActions(vehicle);
	}
}
//------------------------------------------------------------------------------------------------
void DisableHeliRearmActions(IEntity vehicle)
{
	IEntity root = SCR_EntityHelper.GetMainParent(vehicle, true);
	if (!root)
		root = vehicle;

	array<ScriptedUserAction> actions = {};
	CollectRearmActions(root, actions);

	foreach (ScriptedUserAction act : actions)
	{
		if (!act)
			continue;

		// Auf dem Server deaktivieren und prüfen, ob es am Client im UI verschwindet
		act.SetActionEnabled_S(false);
		PrintFormat("[HMD_Rearm] Deaktiviert: %1 (ID=%2)", act.Type().ToString(), act.GetActionID());
	}
}
*/