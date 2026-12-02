/*
Helmet Mounted Display Mod for the Combined Special Warfare Group
Author: Roman Alexander "Trojan" Löwe
Adjusted version from the original "HDTS - Helmet Display" Mod on Workshop:
https://reforger.armaplatform.com/workshop/7BABD785CD00B3F6-HDTS-HelmetDisplay
*/

class CSWG_HMD_Symbology : Managed
{
	protected static const ResourceName LAYOUT = "{61CE74373672265E}UI/Layouts/HUD/CSWG_HMD.layout";
	protected static const ResourceName FPV_TEXTURE = "{621A8E584823A7CA}UI/Textures/HUD/VelocityMarker-100_atlas.edds";
	protected static const ResourceName VANILLA_MAP_MARKERS = "{E23427CAC80DA8B7}UI/Textures/Icons/icons_mapMarkersUI.imageset"; // used for hover circle

	//! Flip to -1 if the horizon line banks the wrong way on your installation
	protected static const float ROLL_SIGN = 1;

	protected static const float MPS_TO_KT = 1.943844;
	protected static const float M_TO_FT = 3.28084;
	protected static const float MPS_TO_FPM = 196.8504;
	protected static const float DEFAULT_VFOV_DEG = 74;

	protected static const float LADDER_LIMIT_DEG = 34;
	protected static const float HORIZON_HALF_WIDTH = 360;
	protected static const float FPV_LIMIT_DEG = 22;
	protected static const float FPV_SIZE = 48.0;
	protected static const float FPV_OFFSET_X = 0.0; // Adjust if FPV icon graphic has internal padding/offset
	protected static const float FPV_OFFSET_Y = 0.0; // Adjust if FPV icon graphic has internal padding/offset
	protected static const float SPEED_FLIGHT_MODE = 20;
	protected static const float HOVER_DRIFT_PX_PER_MPS = 8.0;
	protected static const float BLINK_PERIOD = 0.8;
	protected static const float FUEL_TIMER_UPDATE_INTERVAL = 3.0;

	protected static const float LOW_ROTOR_PCT = 95;
	protected static const float LOW_FUEL_PCT = 10;
	protected static const float SINK_RATE_FPM = -1500;
	protected static const float SINK_RATE_AGL_FT = 500;
	protected static const float ALTITUDE_WARN_AGL_FT = 50;
	protected static const float ALTITUDE_WARN_VSI_FPM = -200;
	protected static const float MARKER_RANGE_FULL = 10000;

	protected Widget m_wRoot;
	protected Widget m_wFrame;

	protected ImageWidget m_imgHorizon;
	protected ImageWidget m_imgFPV;
	protected ImageWidget m_imgHoverCircle;
	protected ImageWidget m_imgHoverPoint;

	protected TextWidget m_txtAirspeed;
	protected TextWidget m_txtAirspeedLabel;
	protected TextWidget m_txtGroundSpeed;
	protected TextWidget m_txtAltitude;
	protected TextWidget m_txtAltitudeLabel;
	protected TextWidget m_txtRadarAlt;
	protected TextWidget m_txtVSI;
	protected TextWidget m_txtHeading;
	protected TextWidget m_txtRotor;
	protected TextWidget m_txtFuel;
	protected TextWidget m_txtFuelTimer;
	protected TextWidget m_txtGForce;
	protected TextWidget m_txtWarning;

	// Target designation
	protected static const int TARGET_POOL = 30;
	protected static const float TARGET_BLINK_PERIOD = 1.0;
	protected static const float BASE_SYMBOL_SIZE = 32.0;

	protected ref array<ImageWidget> m_aTargetMarkers = {};
	protected ref array<TextWidget> m_aTargetLabels = {};
	protected TextWidget m_txtNavLine;

	protected ref array<ref CSWG_HMD_Target> m_aTargets = {};
	protected ref array<ref CSWG_HMD_Target> m_aTargetsOrdered = {};

	protected float m_fTargetBlinkClock;
	protected float m_fDebugTargetClock;
	protected float m_fPilotSymbolFactor = 1.0;

	protected ref Color m_cTargetMatched = new Color(0.35, 1, 0.45, 1);
	protected ref Color m_cTargetOther = new Color(1, 0.72, 0.24, 1);
	protected ref Color m_cWaypoint = new Color(1, 0.45, 1, 1);

	// Camera frame of the current frame, filled by UpdateWorldSymbology and reused for target projection
	protected bool m_bCameraValid;
	protected vector m_vCamPos;
	protected vector m_vCamRight;
	protected vector m_vCamUp;
	protected vector m_vCamForward;
	protected float m_fCameraFocal;

	// Nav selection: key of the waypoint/marker the pilot picked with the cycle key, empty = provider default
	protected string m_sNavSelection;
	protected string m_sNavSelectionText = "NAV: AUTO";
	protected ref array<string> m_aNavKeys = {};

	protected float m_fRenderWidth;
	protected float m_fRenderHeight;
	protected float m_fScreenCenterX;
	protected float m_fScreenCenterY;

	protected int m_iBrightness = 10;
	protected float m_fBlinkClock;
	protected bool m_bLayoutDirty = true;
	protected WorldTimestamp m_LastFuelUpdate;
	protected string m_sOptionMode = "";
	protected int m_iMarkerDetail = 2;

	//------------------------------------------------------------------------------------------------
	void CSWG_HMD_Symbology()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		m_wRoot = workspace.CreateWidgets(LAYOUT);
		if (!m_wRoot)
		{
			Print("[CSWG HMD] Could not create the HMD layout " + LAYOUT, LogLevel.WARNING);
			return;
		}

		CacheWidgets();
		ApplyBrightness();
		m_LastFuelUpdate = GetGame().GetWorld().GetTimestamp();
	}

	//------------------------------------------------------------------------------------------------
	void Destroy()
	{
		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();

		m_wRoot = null;
	}

	//------------------------------------------------------------------------------------------------
	bool IsValid()
	{
		return m_wRoot != null;
	}

	//------------------------------------------------------------------------------------------------
	int GetBrightness()
	{
		return m_iBrightness;
	}

	//------------------------------------------------------------------------------------------------
	void SetBrightness(int level)
	{
		m_iBrightness = Math.ClampInt(level, 0, 10);
		ApplyBrightness();
	}

	//------------------------------------------------------------------------------------------------
	float GetPilotSymbolFactor()
	{
		return m_fPilotSymbolFactor;
	}

	//------------------------------------------------------------------------------------------------
	void SetPilotSymbolFactor(float factor)
	{
		m_fPilotSymbolFactor = Math.Clamp(factor, 0.25, 4.0);
	}

	//------------------------------------------------------------------------------------------------
	void SetNavSelection(string key)
	{
		m_sNavSelection = key;
		if (key.IsEmpty())
			m_sNavSelectionText = "NAV: AUTO";
	}

	//------------------------------------------------------------------------------------------------
	string GetNavSelectionText()
	{
		return m_sNavSelectionText;
	}

	//------------------------------------------------------------------------------------------------
	void SetMarkerDetailSetting(int markerDetailSetting)
	{
		m_iMarkerDetail = Math.ClampInt(markerDetailSetting, 0, 3);
	}

	//------------------------------------------------------------------------------------------------
	int GetMarkerDetailSetting()
	{
		return m_iMarkerDetail;
	}

	//------------------------------------------------------------------------------------------------
	void SetOptionModeInfo(string optionModeNew)
	{
		m_sOptionMode = optionModeNew;
	}

	//------------------------------------------------------------------------------------------------
	string CycleNav()
	{
		int count = m_aNavKeys.Count();
		if (count == 0)
		{
			m_sNavSelection = string.Empty;
			m_sNavSelectionText = "NAV: AUTO (no waypoints in view)";
			Print(m_sNavSelectionText);
			return m_sNavSelection;
		}

		int next = 0;
		if (!m_sNavSelection.IsEmpty())
		{
			int current = m_aNavKeys.Find(m_sNavSelection);
			if (current >= 0)
				next = current + 1;
		}

		if (next >= count)
		{
			m_sNavSelection = string.Empty;
			m_sNavSelectionText = "NAV: AUTO";
			Print(m_sNavSelectionText);
			return m_sNavSelection;
		}

		m_sNavSelection = m_aNavKeys[next];
		m_sNavSelectionText = "NAV: " + m_sNavSelection;
		Print(m_sNavSelectionText);

		return m_sNavSelection;
	}

	//------------------------------------------------------------------------------------------------
	static string NavKey(notnull CSWG_HMD_Target target)
	{
		vector p = target.vectorPosition;
		return target.targetSource + "|" + target.labelName + "|" + Math.Round(p[0]).ToString() + "/" + Math.Round(p[2]).ToString();
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyBrightness()
	{
		if (!m_wRoot)
			return;

		m_wRoot.SetOpacity(m_iBrightness / 10.0);
	}

	//------------------------------------------------------------------------------------------------
	protected void CacheWidgets()
	{
		m_wFrame = m_wRoot.FindAnyWidget("Frame");
		m_imgHorizon = ImageWidget.Cast(m_wRoot.FindAnyWidget("Horizon"));
		m_imgFPV = ImageWidget.Cast(m_wRoot.FindAnyWidget("FPVimg"));
		m_imgHoverCircle = ImageWidget.Cast(m_wRoot.FindAnyWidget("Hover_Circle"));
		m_imgHoverPoint = ImageWidget.Cast(m_wRoot.FindAnyWidget("Hover_Point"));

		m_txtAirspeed = TextWidget.Cast(m_wRoot.FindAnyWidget("Airspeed"));
		m_txtAirspeedLabel = TextWidget.Cast(m_wRoot.FindAnyWidget("AirspeedLabel"));
		m_txtGroundSpeed = TextWidget.Cast(m_wRoot.FindAnyWidget("GroundSpeed"));
		m_txtAltitude = TextWidget.Cast(m_wRoot.FindAnyWidget("Altitude"));
		m_txtAltitudeLabel = TextWidget.Cast(m_wRoot.FindAnyWidget("AltitudeLabel"));
		m_txtRadarAlt = TextWidget.Cast(m_wRoot.FindAnyWidget("RadarAlt"));
		m_txtVSI = TextWidget.Cast(m_wRoot.FindAnyWidget("VSI"));
		m_txtHeading = TextWidget.Cast(m_wRoot.FindAnyWidget("Heading"));
		m_txtRotor = TextWidget.Cast(m_wRoot.FindAnyWidget("Rotor"));
		m_txtFuel = TextWidget.Cast(m_wRoot.FindAnyWidget("Fuel"));
		m_txtFuelTimer = TextWidget.Cast(m_wRoot.FindAnyWidget("FuelTimer"));
		m_txtGForce = TextWidget.Cast(m_wRoot.FindAnyWidget("GForce"));
		m_txtWarning = TextWidget.Cast(m_wRoot.FindAnyWidget("Warning"));
		m_txtNavLine = TextWidget.Cast(m_wRoot.FindAnyWidget("NavLine"));

		m_aTargetMarkers.Clear();
		m_aTargetLabels.Clear();

		for (int i = 0; i < TARGET_POOL; i++)
		{
			ImageWidget marker = ImageWidget.Cast(m_wRoot.FindAnyWidget("Target" + i));
			if (marker)
				marker.SetRotation(45);
			m_aTargetMarkers.Insert(marker);

			TextWidget targetLabel = TextWidget.Cast(m_wRoot.FindAnyWidget("TargetLabel" + i));
			if (targetLabel)
			{
				targetLabel.SetExactFontSize(12);
				targetLabel.SetTextWrapping(false);
			}
			m_aTargetLabels.Insert(targetLabel);
		}

		if (m_imgFPV)
			m_imgFPV.LoadImageTexture(0, FPV_TEXTURE);
		if (m_imgHoverCircle)
			m_imgHoverCircle.LoadImageFromSet(0, VANILLA_MAP_MARKERS, "circle-2");
		if (m_imgHoverPoint)
			m_imgHoverPoint.LoadImageFromSet(0, VANILLA_MAP_MARKERS, "dot-2");
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateScreenMetrics()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		float w = workspace.DPIUnscale(workspace.GetWidth());
		float h = workspace.DPIUnscale(workspace.GetHeight());
		if (w < 1 || h < 1)
			return;

		if (!m_bLayoutDirty && Math.AbsFloat(w - m_fRenderWidth) < 0.5 && Math.AbsFloat(h - m_fRenderHeight) < 0.5)
			return;

		m_fRenderWidth = w;
		m_fRenderHeight = h;
		m_fScreenCenterX = w * 0.5;
		m_fScreenCenterY = h * 0.5;
		m_bLayoutDirty = false;

		LayoutStatic();
	}

	//------------------------------------------------------------------------------------------------
	protected void LayoutStatic()
	{
		if (m_wFrame)
		{
			FrameSlot.SetPos(m_wFrame, 0, 0);
			FrameSlot.SetSize(m_wFrame, m_fRenderWidth, m_fRenderHeight);
		}

		float left = m_fScreenCenterX - 330;
		float right = m_fScreenCenterX + 330;

		Place(m_imgFPV, m_fScreenCenterX, m_fScreenCenterY, FPV_SIZE, FPV_SIZE);
		Place(m_imgHoverCircle, m_fScreenCenterX, m_fScreenCenterY + 200, 128, 128);
		Place(m_imgHoverPoint, m_fScreenCenterX, m_fScreenCenterY + 200, 128, 128);

		Place(m_txtAirspeed, left, m_fScreenCenterY - 10, 120, 40);
		Place(m_txtAirspeedLabel, left, m_fScreenCenterY - 38, 120, 22);
		Place(m_txtGroundSpeed, left, m_fScreenCenterY + 20, 120, 22);

		Place(m_txtAltitude, right, m_fScreenCenterY - 10, 140, 40);
		Place(m_txtAltitudeLabel, right, m_fScreenCenterY - 38, 140, 22);
		Place(m_txtRadarAlt, right, m_fScreenCenterY + 20, 140, 26);
		Place(m_txtVSI, right, m_fScreenCenterY + 48, 140, 22);

		Place(m_txtHeading, m_fScreenCenterX, m_fScreenCenterY - 250, 110, 34);

		Place(m_txtGForce, left, m_fScreenCenterY + 226, 140, 22);
		Place(m_txtRotor, left, m_fScreenCenterY + 252, 140, 26);

		Place(m_txtFuelTimer, right, m_fScreenCenterY + 226, 160, 22);
		Place(m_txtFuel, right, m_fScreenCenterY + 252, 160, 26);

		Place(m_txtWarning, m_fScreenCenterX, m_fScreenCenterY + 150, 360, 32);
		Place(m_txtNavLine, m_fScreenCenterX, m_fScreenCenterY + 252, 520, 22);

		for (int i = 0; i < m_aTargetMarkers.Count(); i++)
		{
			if (m_aTargetMarkers[i])
				FrameSlot.SetSize(m_aTargetMarkers[i], BASE_SYMBOL_SIZE, BASE_SYMBOL_SIZE);
			if (m_aTargetLabels[i])
				FrameSlot.SetSize(m_aTargetLabels[i], 260, 22);
		}

		if (m_imgHorizon)
			FrameSlot.SetSize(m_imgHorizon, HORIZON_HALF_WIDTH * 2, 2);
	}

	//------------------------------------------------------------------------------------------------
	protected void Place(Widget w, float x, float y, float width, float height)
	{
		if (!w)
			return;

		FrameSlot.SetSize(w, width, height);
		FrameSlot.SetPos(w, x - width * 0.5, y - height * 0.5);
	}

	//------------------------------------------------------------------------------------------------
	protected void Show(Widget w, bool visible)
	{
		if (w)
			w.SetVisible(visible);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetText(TextWidget w, string text)
	{
		if (w)
			w.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull IEntity vehicle, notnull VehicleHelicopterSimulation sim, float timeSlice, CSWG_HMD_FuelComputer fuelComputer)
	{
		if (!m_wRoot)
			return;

		UpdateScreenMetrics();

		m_fBlinkClock += timeSlice;
		if (m_fBlinkClock > BLINK_PERIOD)
			m_fBlinkClock -= BLINK_PERIOD;
		bool blinkOn = m_fBlinkClock < BLINK_PERIOD * 0.5;

		vector velocity = sim.GetVelocity();
		vector velocityLocal = sim.GetVelocityLocal();
		float forwardKt = velocityLocal[2] * MPS_TO_KT;
		vector horizontal = velocity;
		horizontal[1] = 0;
		float groundKt = horizontal.Length() * MPS_TO_KT;
		float vsiFpm = velocity[1] * MPS_TO_FPM;

		vector origin = vehicle.GetOrigin();
		float baroFt = origin[1] * M_TO_FT;
		float aglMeters = sim.GetAltitudeAGL();
		if (aglMeters < 0)
		{
			BaseWorld world = vehicle.GetWorld();
			if (world)
				aglMeters = origin[1] - world.GetSurfaceY(origin[0], origin[2]);
		}
		float aglFt = Math.Max(aglMeters, 0) * M_TO_FT;

		float heading = GetHeadingDeg(vehicle);

		float rotorPct = 0;
		if (sim.RotorCount() > 0)
		{
			float target = sim.RotorGetRPMTarget(0);
			if (target > 1)
				rotorPct = sim.RotorGetRPM(0) / target * 100;
		}
		bool engineOn = sim.EngineIsOn();

		float fuelPct = -1;
		FuelManagerComponent fuel = FuelManagerComponent.Cast(vehicle.FindComponent(FuelManagerComponent));
		if (fuel && fuel.GetTotalMaxFuel() > 0)
			fuelPct = fuel.GetTotalFuel() / fuel.GetTotalMaxFuel() * 100;

		float gForce = sim.GetGForceMagnitude();

		string speedText;
		if (forwardKt < -1)
			speedText = "R" + Math.Round(-forwardKt).ToString();
		else
			speedText = Math.Round(Math.Max(forwardKt, 0)).ToString();

		SetText(m_txtAirspeed, speedText);
		SetText(m_txtAirspeedLabel, "KIAS");
		SetText(m_txtGroundSpeed, "GS " + Math.Round(groundKt).ToString());

		SetText(m_txtAltitude, Math.Round(baroFt).ToString());
		SetText(m_txtAltitudeLabel, "FT MSL");

		if (aglFt < 1500) // TODO: Change depending on Airframe
			SetText(m_txtRadarAlt, "R " + Math.Round(aglFt).ToString());
		else
			SetText(m_txtRadarAlt, "R ----");

		int vsiRounded = Math.Round(vsiFpm / 50) * 50;
		string vsiText;
		if (vsiRounded > 0)
			vsiText = "+" + vsiRounded.ToString();
		else
			vsiText = vsiRounded.ToString();
		SetText(m_txtVSI, vsiText + " FPM");

		SetText(m_txtHeading, GetCardinalDirection8(heading));

		if (engineOn)
			SetText(m_txtRotor, "NR " + Math.Round(rotorPct).ToString() + "%");
		else
			SetText(m_txtRotor, "NR " + Math.Round(rotorPct).ToString() + "% ENG OFF");

		if (fuelPct >= 0)
			SetText(m_txtFuel, "FUEL " + Math.Round(fuelPct).ToString() + "%");
		else
			SetText(m_txtFuel, "FUEL --");

		WorldTimestamp currentTime = GetGame().GetWorld().GetTimestamp();
		float deltaLastUpdate = currentTime.DiffSeconds(m_LastFuelUpdate);
		if (deltaLastUpdate > FUEL_TIMER_UPDATE_INTERVAL && fuelComputer)
		{
			m_LastFuelUpdate = currentTime;
			SetText(m_txtFuelTimer, fuelComputer.GetRemainingTimeOnFuel(vehicle, deltaLastUpdate));
		}

		SetText(m_txtGForce, string.Format("%1 G", (Math.Round(gForce * 10) / 10).ToString(1, 1)));

		bool airborne = !sim.HasAnyGroundContact();
		string warning = GetWarningMessage(engineOn, rotorPct, vsiFpm, aglFt, fuelPct, airborne);
		if (m_txtWarning)
		{
			m_txtWarning.SetText(warning);
			m_txtWarning.SetVisible(!warning.IsEmpty() && blinkOn);
		}

		UpdateWorldSymbology(velocity, velocityLocal, forwardKt);
		UpdateTargets(vehicle, heading, groundKt, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetWarningMessage(bool engineOn, float rotorPct, float vsiFpm, float aglFt, float fuelPct, bool airborne)
	{
		if (airborne && !engineOn)
			return "ENGINE OFF";

		if (airborne && engineOn && rotorPct > 5 && rotorPct < LOW_ROTOR_PCT)
			return "LOW ROTOR";

		if (airborne && vsiFpm < SINK_RATE_FPM && aglFt < SINK_RATE_AGL_FT)
			return "SINK RATE";

		if (airborne && aglFt < ALTITUDE_WARN_AGL_FT && vsiFpm < ALTITUDE_WARN_VSI_FPM)
			return "ALTITUDE";

		if (fuelPct >= 0 && fuelPct < LOW_FUEL_PCT)
			return "LOW FUEL";

		if (!m_sOptionMode.IsEmpty())
			return m_sOptionMode;

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateWorldSymbology(vector velocity, vector velocityLocal, float speedIAS)
	{
		CameraManager cameraManager = GetGame().GetCameraManager();
		CameraBase camera;
		if (cameraManager)
			camera = cameraManager.CurrentCamera();

		if (!camera)
		{
			Show(m_imgHorizon, false);
			Show(m_imgFPV, false);
			m_bCameraValid = false;
			return;
		}

		vector camMat[4];
		camera.GetWorldTransform(camMat);
		vector right = camMat[0];
		vector up = camMat[1];
		vector forward = camMat[2];

		float fov = camera.GetVerticalFOV();
		if (fov < 5 || fov > 170)
			fov = DEFAULT_VFOV_DEG;
		float focal = (m_fRenderHeight * 0.5) / Math.Tan(fov * 0.5 * Math.DEG2RAD);

		m_vCamPos = camMat[3];
		m_vCamRight = right;
		m_vCamUp = up;
		m_vCamForward = forward;
		m_fCameraFocal = focal;
		m_bCameraValid = true;

		float camPitch = Math.Asin(Math.Clamp(forward[1], -1, 1)) * Math.RAD2DEG;
		float sx = right[1];
		float sy = up[1];
		float len = Math.Sqrt(sx * sx + sy * sy);
		if (len < 0.001)
		{
			sx = 0;
			sy = 1;
		}
		else
		{
			sx = sx / len;
			sy = sy / len;
		}
		float lineAngle = Math.Atan2(sx, sy) * Math.RAD2DEG * ROLL_SIGN;

		if (m_imgHorizon)
		{
			float d = ElevationToPixels(0, camPitch, focal);
			bool visible = Math.AbsFloat(camPitch) < LADDER_LIMIT_DEG + 30;
			m_imgHorizon.SetVisible(visible);
			if (visible)
			{
				FrameSlot.SetPos(m_imgHorizon, m_fScreenCenterX + sx * d - HORIZON_HALF_WIDTH, m_fScreenCenterY - sy * d - 1);
				m_imgHorizon.SetRotation(lineAngle);
			}
		}

		if (m_imgFPV)
		{
			bool visible = speedIAS >= SPEED_FLIGHT_MODE;
			if (visible)
			{
				float vx = vector.Dot(velocity, right);
				float vy = vector.Dot(velocity, up);
				float vz = vector.Dot(velocity, forward);
				if (vz <= 0.5)
				{
					visible = false;
				}
				else
				{
					float ax = Math.Clamp(Math.Atan2(vx, vz) * Math.RAD2DEG, -FPV_LIMIT_DEG, FPV_LIMIT_DEG);
					float ay = Math.Clamp(Math.Atan2(vy, vz) * Math.RAD2DEG, -FPV_LIMIT_DEG, FPV_LIMIT_DEG);
					float px = Math.Tan(ax * Math.DEG2RAD) * focal;
					float py = Math.Tan(ay * Math.DEG2RAD) * focal;
					float halfFpv = FPV_SIZE * 0.5;
					FrameSlot.SetPos(m_imgFPV, m_fScreenCenterX + px - halfFpv + FPV_OFFSET_X, m_fScreenCenterY - py - halfFpv + FPV_OFFSET_Y);
				}
			}
			m_imgFPV.SetVisible(visible);
		}

		bool hoverVisible = speedIAS < SPEED_FLIGHT_MODE;
		if (m_imgHoverCircle)
			m_imgHoverCircle.SetVisible(hoverVisible);

		if (m_imgHoverPoint)
		{
			m_imgHoverPoint.SetVisible(hoverVisible);
			if (hoverVisible)
			{
				float hoverCenterX = m_fScreenCenterX;
				float hoverCenterY = m_fScreenCenterY + 200;
				float pointSize = 128.0;
				float maxOffset = 128.0;

				float dx = velocityLocal[0] * HOVER_DRIFT_PX_PER_MPS;
				float dy = -velocityLocal[2] * HOVER_DRIFT_PX_PER_MPS;

				float mag = Math.Sqrt(dx * dx + dy * dy);
				if (mag > maxOffset && mag > 0.001)
				{
					float scale = maxOffset / mag;
					dx *= scale;
					dy *= scale;
				}
				FrameSlot.SetPos(m_imgHoverPoint, (hoverCenterX + dx) - pointSize * 0.5, (hoverCenterY + dy) - pointSize * 0.5);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateTargets(notnull IEntity vehicle, float ownHeading, float groundKt, float timeSlice)
	{
		int count = 0;
		if (CSWG_HMD_TargetRegistry.Count() > 0)
			count = CSWG_HMD_TargetRegistry.Collect(vehicle, m_aTargets);

		m_fTargetBlinkClock += timeSlice;
		if (m_fTargetBlinkClock > TARGET_BLINK_PERIOD)
			m_fTargetBlinkClock -= TARGET_BLINK_PERIOD;
		bool blinkOn = m_fTargetBlinkClock < TARGET_BLINK_PERIOD * (2.0 / 3.0);

		m_fDebugTargetClock += timeSlice;
		if (m_fDebugTargetClock > 5)
		{
			m_fDebugTargetClock = 0;
			Print(string.Format("[HDTS] targets: providers=%1 collected=%2 camera=%3", CSWG_HMD_TargetRegistry.Count(), count, m_bCameraValid.ToString()), LogLevel.NORMAL);
		}

		if (count == 0 || !m_bCameraValid)
		{
			m_aNavKeys.Clear();
			HideTargets();
			return;
		}

		vector ownPos = vehicle.GetOrigin();
		bool showWaypoints = true;

		m_aTargetsOrdered.Clear();
		CSWG_HMD_Target primaryWaypoint;

		foreach (CSWG_HMD_Target target : m_aTargets)
		{
			if (!target)
				continue;

			target.filterRange = vector.Distance(ownPos, target.vectorPosition);
			if (target.targetKind == CSWG_HMD_ETargetKind.MARKER && target.filterRange > MARKER_RANGE_FULL)
				continue;
			if (target.targetKind == CSWG_HMD_ETargetKind.WAYPOINT && !showWaypoints)
				continue;

			if (target.isPrimary && target.targetKind == CSWG_HMD_ETargetKind.WAYPOINT && !primaryWaypoint)
				primaryWaypoint = target;

			int index = m_aTargetsOrdered.Count();
			while (index > 0 && CompareTargets(target, m_aTargetsOrdered[index - 1]) < 0)
				index--;
			m_aTargetsOrdered.InsertAt(target, index);
		}

		m_aNavKeys.Clear();
		CSWG_HMD_Target selected;
		foreach (CSWG_HMD_Target candidate : m_aTargetsOrdered)
		{
			if (candidate.targetKind != CSWG_HMD_ETargetKind.WAYPOINT)
				continue;

			string key = NavKey(candidate);
			m_aNavKeys.Insert(key);
			if (!selected && !m_sNavSelection.IsEmpty() && key == m_sNavSelection)
				selected = candidate;
		}

		if (selected)
		{
			primaryWaypoint = selected;
			int selectedIndex = m_aTargetsOrdered.Find(selected);
			if (selectedIndex >= TARGET_POOL)
			{
				m_aTargetsOrdered.RemoveOrdered(selectedIndex);
				m_aTargetsOrdered.InsertAt(selected, 0);
			}
		}

		if (!primaryWaypoint)
		{
			foreach (CSWG_HMD_Target candidate : m_aTargetsOrdered)
			{
				if (candidate.targetKind == CSWG_HMD_ETargetKind.WAYPOINT)
				{
					primaryWaypoint = candidate;
					break;
				}
			}
		}

		int shown = 0;
		int ccipIdx = 0;
		foreach (CSWG_HMD_Target target : m_aTargetsOrdered)
		{
			bool isCCIP = (target.targetKind == CSWG_HMD_ETargetKind.CCIP);
			int slotIdx = -1;

			if (isCCIP)
			{
				// CCIP zählt nicht in shown/TARGET_POOL mit; nutzt vordere Slots ab ccipIdx
				slotIdx = ccipIdx;
				ccipIdx++;
			}
			else
			{
				if (shown >= TARGET_POOL)
					continue;
				slotIdx = shown;
				shown++;
			}

			if (slotIdx < 0 || slotIdx >= m_aTargetMarkers.Count() || slotIdx >= m_aTargetLabels.Count())
				continue;

			ImageWidget symbol = m_aTargetMarkers[slotIdx];
			TextWidget label = m_aTargetLabels[slotIdx];
			if (!symbol || !label)
				continue;

			vector rel = target.vectorPosition - m_vCamPos;
			float vx = vector.Dot(rel, m_vCamRight);
			float vy = vector.Dot(rel, m_vCamUp);
			float vz = vector.Dot(rel, m_vCamForward);
			vector screen = vector.Zero;
			bool inView = vz > 1;
			if (inView)
			{
				screen[0] = m_fScreenCenterX + vx / vz * m_fCameraFocal;
				screen[1] = m_fScreenCenterY - vy / vz * m_fCameraFocal;
				inView = screen[0] >= 0 && screen[0] <= m_fRenderWidth && screen[1] >= 0 && screen[1] <= m_fRenderHeight;
			}

			float defaultRotation = 45;
			bool blink = false;
			bool hideLabel = false;
			Color color = target.color;

			if (isCCIP)
			{
				defaultRotation = 0;
				bool isDot = (target.targetSource == "CCIP_DOT");
				blink = !isDot;
				hideLabel = isDot;
				if (!color)
					color = m_cTargetMatched;
			}
			else if (target.targetKind == CSWG_HMD_ETargetKind.TARGET)
			{
				blink = target.codeMatched;
				if (!color)
				{
					if (target.codeMatched)
						color = m_cTargetMatched;
					else
						color = m_cTargetOther;
				}
			}
			else if (target.targetKind == CSWG_HMD_ETargetKind.WAYPOINT)
			{
				defaultRotation = 0;
				if (!color)
					color = m_cWaypoint;
			}
			else
			{
				defaultRotation = 0;
				if (!color)
					color = m_cTargetOther;
			}

			float size = BASE_SYMBOL_SIZE * target.GetIconScale() * m_fPilotSymbolFactor;
			float halfSize = size * 0.5;

			bool visible = inView && (!blink || blinkOn);
			ApplyTargetSymbolVisual(symbol, target, color, defaultRotation);
			label.SetColor(color);
			symbol.SetVisible(visible);
			label.SetVisible(inView && !blink && !hideLabel);
			if (!inView)
				continue;

			FrameSlot.SetSize(symbol, size, size);
			FrameSlot.SetPos(symbol, screen[0] - halfSize, screen[1] - halfSize);

			if (hideLabel || m_iMarkerDetail <= 0)
			{
				label.SetText("");
			}
			else if (m_iMarkerDetail == 1)
			{
				label.SetText(target.labelName + "  ");
			}
			else if (m_iMarkerDetail == 2)
			{
				if (target.targetKind == CSWG_HMD_ETargetKind.WAYPOINT)
					label.SetText(target.labelName + "  " + FormatRange(target.filterRange));
				else
					label.SetText(target.labelName + "  ");
			}
			else
			{
				label.SetText(target.labelName + "  " + FormatRange(target.filterRange));
			}

			float labelWidth = 260;
			float labelGap = 0;
			FrameSlot.SetSize(label, labelWidth, 14);
			FrameSlot.SetPos(label, screen[0] - labelWidth * 0.5, screen[1] + halfSize + labelGap);
		}

		int usedSlots = Math.Max(shown, ccipIdx);
		for (int i = usedSlots; i < m_aTargetMarkers.Count(); i++)
		{
			Show(m_aTargetMarkers[i], false);
			Show(m_aTargetLabels[i], false);
		}

		if (m_txtNavLine)
		{
			if (primaryWaypoint)
			{
				string source = primaryWaypoint.targetSource;
				if (source.IsEmpty())
					source = "WPT";

				string ete;
				float groundMps = groundKt / MPS_TO_KT;
				if (groundMps > 5)
					ete = "  ETE " + FormatEte(primaryWaypoint.filterRange / groundMps);

				m_txtNavLine.SetText(string.Format("%1 %2  %3  %4%5", source, primaryWaypoint.labelName, FormatRange(primaryWaypoint.filterRange), FormatBearing(ownPos, primaryWaypoint.vectorPosition, ownHeading), ete));
				if (primaryWaypoint.color)
					m_txtNavLine.SetColor(primaryWaypoint.color);
				else
					m_txtNavLine.SetColor(m_cWaypoint);
				m_txtNavLine.SetVisible(true);
			}
			else
			{
				m_txtNavLine.SetVisible(false);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HideTargets()
	{
		for (int i = 0; i < TARGET_POOL; i++)
		{
			Show(m_aTargetMarkers[i], false);
			Show(m_aTargetLabels[i], false);
		}
		Show(m_txtNavLine, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static int CompareTargets(notnull CSWG_HMD_Target a, notnull CSWG_HMD_Target b)
	{
		bool aIsCCIP = (a && a.targetKind == CSWG_HMD_ETargetKind.CCIP);
		bool bIsCCIP = (b && b.targetKind == CSWG_HMD_ETargetKind.CCIP);

		if (aIsCCIP && !bIsCCIP)
			return -1; // CCIP immer zuerst

		if (!aIsCCIP && bIsCCIP)
			return 1;

		if (aIsCCIP && bIsCCIP)
			return 0;
		if (a.targetKind != b.targetKind)
			return a.targetKind - b.targetKind;

		if (a.filterRange < b.filterRange)
			return -1;
		if (a.filterRange > b.filterRange)
			return 1;
		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected static string FormatBearing(vector from, vector to, float ownHeading)
	{
		float bearing = GetBearingDeg(from, to);
		float relative = bearing - ownHeading;
		while (relative > 180)
			relative -= 360;
		while (relative < -180)
			relative += 360;

		string side = "L";
		if (relative > 0)
			side = "R";

		return string.Format("BRG %1  %2%3", Math.Round(bearing).ToString(3, 0), side, Math.Round(Math.AbsFloat(relative)).ToString());
	}

	//------------------------------------------------------------------------------------------------
	protected static string FormatEte(float seconds)
	{
		int total = Math.Round(seconds);
		if (total < 3600)
			return (total / 60).ToString() + ":" + (total % 60).ToString(2);

		return "N.A.";
	}

	//------------------------------------------------------------------------------------------------
	protected static string FormatRange(float metres)
	{
		if (metres < 1000)
			return Math.Round(metres).ToString() + " M";

		return (Math.Round(metres / 100) / 10).ToString(1, 1) + " KM";
	}

	//------------------------------------------------------------------------------------------------
	protected static float GetBearingDeg(vector from, vector to)
	{
		vector delta = to - from;
		float bearing = Math.Atan2(delta[0], delta[2]) * Math.RAD2DEG;
		while (bearing < 0)
			bearing += 360;
		while (bearing >= 360)
			bearing -= 360;
		return bearing;
	}

	//------------------------------------------------------------------------------------------------
	protected float ElevationToPixels(float elevationDeg, float camPitchDeg, float focal)
	{
		float delta = Math.Clamp(elevationDeg - camPitchDeg, -80, 80);
		return Math.Tan(delta * Math.DEG2RAD) * focal;
	}

	//------------------------------------------------------------------------------------------------
	protected static float GetHeadingDeg(notnull IEntity fallbackEntity)
	{
		vector forward;
		BaseWorld world = fallbackEntity.GetWorld();

		if (world)
		{
			vector camMat[4];
			world.GetCurrentCamera(camMat);
			forward = camMat[2]; // index 2 is the forward camera
		}
		else
		{
			forward = fallbackEntity.GetWorldTransformAxis(2);
		}

		forward[1] = 0; // ignore pitch
		if (forward.LengthSq() < 0.0001)
			return 0;

		float heading = Math.Atan2(forward[0], forward[2]) * Math.RAD2DEG;
		while (heading < 0)
			heading += 360;
		while (heading >= 360)
			heading -= 360;

		return heading;
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetCardinalDirection8(float headingDeg)
	{
		static const string DIRS[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

		float normalized = headingDeg;
		while (normalized < 0)
			normalized += 360;
		while (normalized >= 360)
			normalized -= 360;

		int index = Math.Floor((normalized + 22.5) / 45.0);
		return DIRS[index % 8];
	}

	//------------------------------------------------------------------------------------------------
	//! Applies target icon texture/quad when provided, or keeps standard geometric symbol rendering
	protected void ApplyTargetSymbolVisual(notnull ImageWidget symbol, notnull CSWG_HMD_Target target, notnull Color fallbackColor, float defaultRotation)
	{
		if (target.HasIconTexture())
		{
			if (!target.iconQuad.IsEmpty())
				symbol.LoadImageFromSet(0, target.iconTexture, target.iconQuad);
			else
				symbol.LoadImageTexture(0, target.iconTexture);

			// Icons are upright unless explicitly rotated
			symbol.SetRotation(0);

			if (target.tintIcon)
				symbol.SetColor(fallbackColor);
			else
				symbol.SetColor(Color.FromInt(Color.WHITE));
			return;
		}

		// Default geometric symbol (marker / square)
		symbol.SetRotation(defaultRotation);
		symbol.SetColor(fallbackColor);
	}
}