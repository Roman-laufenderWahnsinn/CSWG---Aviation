/*
Helmet Mounted Display Mod for the Combined Special Warfare Group
Author: Roman Alexander "Trojan" Löwe
Adjusted version from the original "HDTS - Helmet Display" Mod on Workshop:
https://reforger.armaplatform.com/workshop/7BABD785CD00B3F6-HDTS-HelmetDisplay
*/

enum ECSWG_HMD_Mode
{
	NAV = 0,
	DIM,
	ATAK_SHOW_HIDE,
	CTG_VANILLA_SHOW_HIDE
}

modded class SCR_PlayerController
{
	protected static const string CSWG_HMD_CONTEXT = "CSWG_CSWG_HMD_CONTEXT";
	protected static const string HMD_ACTION_MENU = "CSWG_HMD_Menu";
	protected static const string HMD_ACTION_NEXT = "CSWG_HMD_Next";
	protected static const string HMD_ACTION_OPTION = "CSWG_HMD_Option";

	protected static const bool HMD_REQUIRE_HELMET = true;
	protected static const float HMD_HINT_SECONDS = 4.0;

	protected static const int HMD_BRIGHTNESS_MIN = 0;
	protected static const int HMD_BRIGHTNESS_MAX = 10;
	protected static const int HMD_MARKER_DETAIL_COUNT = 4;

	protected ref CSWG_HMD_Symbology m_HMDSymbology;
	protected ref CSWG_HMD_FuelComputer m_FuelComputer;
	protected IEntity m_TrackedAircraft;

	protected bool m_bHMDEnabled = true;
	protected bool m_bInputInitialized;

	protected int m_iBrightness = 10;
	protected string m_sNavSelection;
	protected int m_iSelectedMode = ECSWG_HMD_Mode.NAV;
	protected int m_iMarkerDetail = 2;

	protected ref array<string> m_aMarkerDetailLabels = {
		"No text on markers",
		"Label only",
		"Label and waypoint distance",
		"All labels and distance"
	};

	//------------------------------------------------------------------------------------------------
	override protected void OnInit(IEntity owner)
	{
		super.OnInit(owner);

		if (System.IsConsoleApp())
			return;

		SetEventMask(EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		super.EOnFrame(owner, timeSlice);

		if (GetGame().GetPlayerController() != this)
			return;

		CSWG_HMD_Update(timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_Update(float timeSlice)
	{
		IEntity vehicle;
		VehicleHelicopterSimulation sim;
		IEntity character;

		bool canUseHMD = CSWG_HMD_FindAircraft(vehicle, sim, character) && !CSWG_HMD_IsInGameMaster();
		if (!canUseHMD)
		{
			CSWG_HMD_TeardownSession();
			return;
		}

		CSWG_HMD_EnsureInputInitialized();
		CSWG_HMD_ActivateContext();

		bool shouldShow = m_bHMDEnabled && (!HMD_REQUIRE_HELMET || CSWG_HMD_HasHelmet(character));
		if (!shouldShow)
		{
			CSWG_HMD_DestroyDisplay();
			return;
		}

		if (m_TrackedAircraft != vehicle)
		{
			m_TrackedAircraft = vehicle;
			m_FuelComputer = new CSWG_HMD_FuelComputer(vehicle);
		}
		else if (!m_FuelComputer)
		{
			m_FuelComputer = new CSWG_HMD_FuelComputer(vehicle);
		}

		if (!m_HMDSymbology)
		{
			CSWG_HMD_Symbology symbology = new CSWG_HMD_Symbology();
			if (!symbology.IsValid())
				return;

			m_HMDSymbology = symbology;
			m_HMDSymbology.SetBrightness(m_iBrightness);
			m_HMDSymbology.SetNavSelection(m_sNavSelection);
			m_HMDSymbology.SetMarkerDetailSetting(m_iMarkerDetail);
		}

		m_HMDSymbology.Update(vehicle, sim, timeSlice, m_FuelComputer);
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_TeardownSession()
	{
		CSWG_HMD_DestroyDisplay();
		m_FuelComputer = null;
		m_TrackedAircraft = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_DestroyDisplay()
	{
		if (!m_HMDSymbology)
			return;

		m_HMDSymbology.Destroy();
		m_HMDSymbology = null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CSWG_HMD_FindAircraft(out IEntity vehicle, out VehicleHelicopterSimulation sim, out IEntity character)
	{
		vehicle = null;
		sim = null;
		character = GetControlledEntity();
		if (!character)
			return false;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.FindComponent(SCR_CompartmentAccessComponent));
		if (!access || !access.IsInCompartment())
			return false;

		BaseCompartmentSlot slot = access.GetCompartment();
		if (!slot || slot.GetType() != ECompartmentType.PILOT)
			return false;

		vehicle = SCR_CompartmentAccessComponent.GetVehicleIn(character);
		if (!vehicle)
			return false;

		sim = VehicleHelicopterSimulation.Cast(vehicle.FindComponent(VehicleHelicopterSimulation));
		return sim != null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CSWG_HMD_HasHelmet(IEntity character)
	{
		if (!character)
			return false;

		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(character.FindComponent(EquipedLoadoutStorageComponent));
		if (!loadout)
			return false;

		return loadout.GetClothFromArea(LoadoutHeadCoverArea) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_EnsureInputInitialized()
	{
		if (m_bInputInitialized)
			return;

		InputManager inputManager = GetGame().GetInputManager();
		if (!inputManager)
			return;

		inputManager.AddActionListener(HMD_ACTION_MENU, EActionTrigger.DOWN, CSWG_HMD_OnMenuAction);
		inputManager.AddActionListener(HMD_ACTION_NEXT, EActionTrigger.DOWN, CSWG_HMD_OnNextAction);
		inputManager.AddActionListener(HMD_ACTION_OPTION, EActionTrigger.DOWN, CSWG_HMD_OnOptionAction);
		m_bInputInitialized = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_ActivateContext()
	{
		InputManager inputManager = GetGame().GetInputManager();
		if (!inputManager)
			return;

		inputManager.ActivateContext(CSWG_HMD_CONTEXT);
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_OnMenuAction()
	{
		m_iSelectedMode = (m_iSelectedMode + 1) % 2;

		switch (m_iSelectedMode)
		{
			case ECSWG_HMD_Mode.NAV:
			{
				CSWG_HMD_ShowHint("Navigation\nNUM7 - next: dimming\nNUM1 - cycle marker details\nNUM3 - select next nav target", "HMD");
				if (m_HMDSymbology)
					m_HMDSymbology.SetOptionModeInfo("");
				break;
			}
			case ECSWG_HMD_Mode.DIM:
			{
				CSWG_HMD_ShowHint("Dimming\nNUM7 - next: Navigation\nNUM1 - brighter HUD\nNUM3 - dimmer/disable HUD", "HMD"); // tmp reduced to only Nav and Dim
				if (m_HMDSymbology)
					m_HMDSymbology.SetOptionModeInfo("dimming");
				break;
			}
			case ECSWG_HMD_Mode.ATAK_SHOW_HIDE:
			{
				CSWG_HMD_ShowHint("ATAK show/hide (WIP)\nNUM7 - next: Map and CTG show/hide\nNUM1 - show/hide waypoints\nNUM3 - show/hide markers", "HMD");
				if (m_HMDSymbology)
					m_HMDSymbology.SetOptionModeInfo("atak show/hide");
				break;
			}
			case ECSWG_HMD_Mode.CTG_VANILLA_SHOW_HIDE:
			{
				CSWG_HMD_ShowHint("Map and CTG show/hide (WIP)\nNUM7 - next: Navigation\nNUM1 - show/hide map markers HUD\nNUM3 - show/hide CTG markers", "HMD");
				if (m_HMDSymbology)
					m_HMDSymbology.SetOptionModeInfo("map+ctg show/hide");
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_OnNextAction()
	{
		if (!m_HMDSymbology)
			return;

		switch (m_iSelectedMode)
		{
			case ECSWG_HMD_Mode.NAV:
			{
				m_HMDSymbology.CycleNav();
				CSWG_HMD_ShowHint(m_HMDSymbology.GetNavSelectionText(), "Nav/Mark selected");
				break;
			}
			case ECSWG_HMD_Mode.DIM:
			{
				HMD_AdjustBrightness(1);
				break;
			}
			case ECSWG_HMD_Mode.ATAK_SHOW_HIDE:
			case ECSWG_HMD_Mode.CTG_VANILLA_SHOW_HIDE:
			{
				// Platzhalter: hier folgt später die Logik für Option 1 (Next)
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_OnOptionAction()
	{
		if (!m_HMDSymbology)
			return;

		switch (m_iSelectedMode)
		{
			case ECSWG_HMD_Mode.NAV:
			{
				m_iMarkerDetail = (m_iMarkerDetail + 1) % HMD_MARKER_DETAIL_COUNT;
				m_HMDSymbology.SetMarkerDetailSetting(m_iMarkerDetail);
				CSWG_HMD_ShowHint(m_aMarkerDetailLabels[m_iMarkerDetail], "Marker details setting");
				break;
			}
			case ECSWG_HMD_Mode.DIM:
			{
				HMD_AdjustBrightness(-1);
				break;
			}
			case ECSWG_HMD_Mode.ATAK_SHOW_HIDE:
			case ECSWG_HMD_Mode.CTG_VANILLA_SHOW_HIDE:
			{
				// Platzhalter: hier folgt später die Logik für Option 2 (Option)
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HMD_AdjustBrightness(int delta)
	{
		int nextBrightness = Math.Clamp(m_iBrightness + delta, HMD_BRIGHTNESS_MIN, HMD_BRIGHTNESS_MAX);
		if (nextBrightness == m_iBrightness)
			return;

		m_iBrightness = nextBrightness;
		if (m_HMDSymbology)
			m_HMDSymbology.SetBrightness(m_iBrightness);
	}

	//------------------------------------------------------------------------------------------------
	protected void CSWG_HMD_ShowHint(string text, string title)
	{
		SCR_HintManagerComponent.ShowCustomHint(text, title, HMD_HINT_SECONDS);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CSWG_HMD_IsInGameMaster()
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager)
			return false;

		return editorManager.IsOpened();
	}
}