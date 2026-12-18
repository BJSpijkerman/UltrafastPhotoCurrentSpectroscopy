from LabControl.DeviceDrivers.ESPBoxCar import ESPBoxCar

bc = ESPBoxCar("/dev/ttyUSB0")

bc.connect()

print(bc.get_id())

bc.disconnect()
