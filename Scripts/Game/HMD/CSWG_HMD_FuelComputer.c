/*
Helmet Mounted Display Mod for the Combined Special Warfare Group
Author: Roman Alexander "Trojan" Löwe
*/

// Helper class for fuel calculation to display remaining flight time on current fuel consumption
class CSWG_HMD_FuelComputer : Managed
{
	protected float m_fLastFuelState;

	//------------------------------------------------------------------------------------------------
	void CSWG_HMD_FuelComputer(notnull IEntity vehicle)
	{
		FuelManagerComponent fuelComp = FuelManagerComponent.Cast(vehicle.FindComponent(FuelManagerComponent));
		if (fuelComp)
			m_fLastFuelState = fuelComp.GetTotalFuel();
	}

	//------------------------------------------------------------------------------------------------
	//! Calculates and returns remaining time on fuel formatted as "M:SS" based on current consumption
	string GetRemainingTimeOnFuel(notnull IEntity vehicle, float deltaLastUpdate)
	{
		if (deltaLastUpdate <= 0.0)
			return "--";

		FuelManagerComponent fuelComp = FuelManagerComponent.Cast(vehicle.FindComponent(FuelManagerComponent));
		if (!fuelComp)
			return "--";

		float remainingFuel = fuelComp.GetTotalFuel();
		if (remainingFuel <= 0.0)
		{
			m_fLastFuelState = 0.0;
			return "--";
		}

		float usedFuel = m_fLastFuelState - remainingFuel;
		m_fLastFuelState = remainingFuel;

		if (usedFuel <= 0.0)
			return "--";

		float burnRatePerSecond = usedFuel / deltaLastUpdate;
		if (burnRatePerSecond <= 0.0)
			return "--";

		float remainingSeconds = remainingFuel / burnRatePerSecond;
		if (remainingSeconds < 1.0)
			return "--";

		int totalSeconds = Math.Floor(remainingSeconds);
		int minutes = totalSeconds / 60;
		int seconds = totalSeconds % 60;

		string secondsText = seconds.ToString();
		if (seconds < 10)
			secondsText = "0" + secondsText;

		return minutes.ToString() + ":" + secondsText;
	}
}