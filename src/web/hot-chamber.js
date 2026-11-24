// The Hot Chamber settings: a chamber thermometer, a chamber heater, or both, set the fan speed.

function fillHotChamber(hotChamber) {
  byId('hotChamberEnabled').checked = hotChamber.enabled;
  fillThermometerOptions(hotChamber.thermometer);
  fillHeaterOptions(hotChamber.heater);
  byId('hotChamberStart').value = hotChamber.start_celsius;
  byId('hotChamberPercent').value = hotChamber.percent;
}

function fillThermometerOptions(selectedName) {
  fillNameOptions(byId('hotChamberThermometer'), availableSensors(), selectedName, '(none)');
}

function fillHeaterOptions(selectedName) {
  fillNameOptions(byId('hotChamberHeater'), availableHeaters(), selectedName, '(none)');
}

// A printer read changes the names offered: the picked ones stay.
function refreshChamberSensors() {
  fillThermometerOptions(byId('hotChamberThermometer').value);
  fillHeaterOptions(byId('hotChamberHeater').value);
}

function readHotChamber() {
  const enabled = byId('hotChamberEnabled').checked;
  const thermometer = byId('hotChamberThermometer').value;
  const heater = byId('hotChamberHeater').value;
  if (enabled && !thermometer && !heater) throw new Error('Hot Chamber: pick the chamber thermometer, the chamber heater, or both');
  return {
    enabled,
    thermometer,
    heater,
    start_celsius: readNumber(byId('hotChamberStart'), 'Chamber start at'),
    percent: readNumber(byId('hotChamberPercent'), 'Hot Chamber speed'),
  };
}
