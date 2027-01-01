#include "ELM327Manager.h"
#include "config.h"

// Longest response accepted. The default of ELMduino (128) is too short for more than about 20 DTCs
const uint16_t ELM327_PAYLOAD_LEN = 256;

void ELM327Manager::checkOrInit(BluetoothSerial *btSerial) {

  if (isDeviceELM327Initialized) {
    return;
  }

  DBG_PRINTLN("ELM327, begining...");

  // ELM327::begin() allocates a new buffer without releasing the one of the previous connection
  free(deviceELM327.payload);
  deviceELM327.payload = NULL;

#ifdef DEBUG_MODE
  if (!deviceELM327.begin(*btSerial, true, 2000, '0', ELM327_PAYLOAD_LEN)) {
#else
  if (!deviceELM327.begin(*btSerial, false, 2000, '0', ELM327_PAYLOAD_LEN)) {
#endif
      DBG_PRINTLN("Couldn't connect to OBD scanner - Phase 2");
      isDeviceELM327Initialized = false;
      return;
  }

  // Set a custom header using ATSH command in order to access additional custom data
  if (deviceELM327.sendCommand_Blocking("AT SH 7E0") != ELM_SUCCESS) {
      DBG_PRINTLN("Unable to set custom header 7E0");
      isDeviceELM327Initialized = false;
      delay(3000);
      return;
  }

  DBG_PRINTLN("Connected to ELM327");
  isDeviceELM327Initialized = true;
}

bool ELM327Manager::isInitialized() {
    return isDeviceELM327Initialized;
}

void ELM327Manager::resetInitState() {
    isDeviceELM327Initialized = false;
    nextDtcReadDelayMs = 0;
    dtcCount = 0;
}

String ELM327Manager::getNbRxStateString() {

  if (deviceELM327.nb_rx_state == ELM_SUCCESS)
    return "SUCCESS";
  else if (deviceELM327.nb_rx_state == ELM_GETTING_MSG)
    return "ELM_GETTING_MSG";
  else if (deviceELM327.nb_rx_state == ELM_MSG_RXD)
    return "ELM_MSG_RXD";
  else if (deviceELM327.nb_rx_state == ELM_NO_RESPONSE)
    return "ERROR: ELM_NO_RESPONSE";
  else if (deviceELM327.nb_rx_state == ELM_BUFFER_OVERFLOW)
    return "ERROR: ELM_BUFFER_OVERFLOW";
  else if (deviceELM327.nb_rx_state == ELM_GARBAGE)
    return "ERROR: ELM_GARBAGE";
  else if (deviceELM327.nb_rx_state == ELM_UNABLE_TO_CONNECT)
    return "ERROR: ELM_UNABLE_TO_CONNECT";
  else if (deviceELM327.nb_rx_state == ELM_NO_DATA)
    return "ERROR: ELM_NO_DATA";
  else if (deviceELM327.nb_rx_state == ELM_STOPPED)
    return "ERROR: ELM_STOPPED";
  else if (deviceELM327.nb_rx_state == ELM_TIMEOUT)
    return "ERROR: ELM_TIMEOUT";
  else if (deviceELM327.nb_rx_state == ELM_GENERAL_ERROR)
    return "ERROR: ELM_GENERAL_ERROR";
  else
    return "ERROR: UNKNOWN ELM STATUS: " + deviceELM327.nb_rx_state;
}

const char* ELM327Manager::getNameForPID(managed_pids pid) {
  return ((PidObj)pidDefs[pid]).getName();
}

float ELM327Manager::getDataForPID(managed_pids pid, bool prefetchNext) {
  
  // Save the last time the value was read for PID
  pidsLastGetDataMs[pid] = millis();

  // Prefetch the next PID
  int next = -1;
  if (prefetchNext && PIDS_PREFETCH_ENABLED) {
    
    next = (abs(((int) pid) + 1)) % MANAGED_PIDS_COUNT;
    pidsLastGetDataMs[next] = millis();
  }

  DBG_PRINT("getDataForPID");
  DBG_PRINT(pid);
  DBG_PRINT(" ");
  DBG_PRINTLN(next);

  return ((PidObj)pidDefs[pid]).getFValue();
}

// Like getDataForPID(), but the PID is read less often so as not to slow down the ones on the display
float ELM327Manager::getDataInBackgroundForPID(managed_pids pid) {
  pidsLastBackgroundGetMs[pid] = millis();
  return pidDefs[pid].getFValue();
}

const char* ELM327Manager::getUnitForPID(managed_pids pid) {

  return ((PidObj)pidDefs[pid]).getUnit();
}

float ELM327Manager::getMinForPID(managed_pids pid) {
  return pidDefs[pid].getFMinValue();
}

float ELM327Manager::getMaxForPID(managed_pids pid) {
  return pidDefs[pid].getFMaxValue();
}

unsigned long ELM327Manager::getLastValueMsForPID(managed_pids pid) {
  return pidDefs[pid].getLastValueMs();
}

// Makes the next read of the PID due now, whatever its delay. It is read only if it is also being requested
void ELM327Manager::readSoon(managed_pids pid) {
  pidsLastReadFromEmlMs[pid] = millis() - pidDefs[pid].getMinReadDelayFromEmlMs() - 1;
}

int ELM327Manager::getDecimalPointForPID(managed_pids pid) {
  
  return ((PidObj)pidDefs[pid]).getFDecimalPoint();
}

managed_pids ELM327Manager::nextPidToRead() {

  bool found = false;
  int next = (int) currentReadingPid;

  while (!found) {

    next = (abs(next + 1)) % MANAGED_PIDS_COUNT;
    found = (isRecentlyGetData((managed_pids)next) || isNeededInBackground((managed_pids)next)) && isTimeToReadFromEml((managed_pids)next);
  
    DBG_PRINT("nextPidToRead");
    DBG_PRINT(currentReadingPid);
    DBG_PRINT(" ");
    DBG_PRINT(found);
    DBG_PRINT(" ");
    DBG_PRINTLN(next);
  }

  return (managed_pids)next;
}

bool ELM327Manager::isRecentlyGetData(managed_pids pid) {

  return (millis() - pidsLastGetDataMs[pid]) < READ_ELM327_DATA_GET_LIMIT_MS;
}

bool ELM327Manager::isNeededInBackground(managed_pids pid) {

  return pidsLastBackgroundGetMs[pid] != 0 && (millis() - pidsLastBackgroundGetMs[pid]) < READ_ELM327_DATA_GET_LIMIT_MS;
}

bool ELM327Manager::isTimeToReadFromEml(managed_pids pid) {

  unsigned long delayMs = pidDefs[pid].getMinReadDelayFromEmlMs();
  if (!isRecentlyGetData(pid)) {
    delayMs = max(delayMs, BACKGROUND_READ_DELAY_MS);
  }

  return (millis() - pidsLastReadFromEmlMs[pid]) > delayMs;
}

void ELM327Manager::readAllData() {

  if (!isDeviceELM327Initialized) {
    DBG_PRINTLN("ELM327, could not read all data because ELM327 is not initialized...");
    return;
  }

  bool isReadCompleted = false;
  PidObj& pObj = pidDefs[currentReadingPid];

  float value = PID_NO_VALUE;

  switch (currentReadingPid)
  {    
    case BATTERY_VOLTAGE:
    {
      value = deviceELM327.batteryVoltage();
      break;
    }

    case COMMANDEDEGR:
    {
      value = deviceELM327.commandedEGR();
      break;
    }

    case EGRERROR:
    {
      value = deviceELM327.egrError();
      break;
    }

    case MANIFOLDPRESSURE:
    {
      value = deviceELM327.manifoldPressure();
      
      // Absolute pressure to relative pressure subtracting 100
      // Converting in bar dividing by 100 (1 bar = 100 kPa)
      value = (value - 100) / 100;
      break;
    }

    case DPF_DIRT_LEVEL:
    {
      value = readDpfDirtLevel();
      break;
    }

    case DPF_KMS_SINCE:
    {
      value = readKmsSinceDpf();
      break;
    }

    case DPF_REGEN_STATUS:
    {
      value = readRegenerationStatus();
      break;
    }

    case ENG_COOLANT_TEMP:
    {
      value = deviceELM327.engineCoolantTemp();
      break;
    }

    case OIL_TEMP:
    {
      value = deviceELM327.oilTemp();
      break;
    }

    case CAT_TEMP_B1S1:
    {
      value = deviceELM327.catTempB1S1();
      break;
    }

    case CAT_TEMP_B1S2:
    {
      value = deviceELM327.catTempB1S2();
      break;
    }

    case CAT_TEMP_B2S1:
    {
      value = deviceELM327.catTempB2S1();
      break;
    }

    case CAT_TEMP_B2S2:
    {
      value = deviceELM327.catTempB2S2();
      break;
    }

    case ENG_LOAD:
    {
      value = deviceELM327.engineLoad();
      break;
    }

    case ENG_RPM:
    {
      value = deviceELM327.rpm();
      break;
    }
  }

  isReadCompleted = isNonBlockingReadCompleted(getNameForPID(currentReadingPid), value);
  isPidQueryPending = !isReadCompleted;
  if (isReadCompleted) {
    if (deviceELM327.nb_rx_state == ELM_SUCCESS) {
      pObj.setFValue(value);
    }
    else {
      pObj.setReadFailed();
    }

    pidsLastReadFromEmlMs[currentReadingPid] = millis();

    currentReadingPid = nextPidToRead();
  }
}

bool ELM327Manager::isNonBlockingReadCompleted(String pidName, float value) {

  bool readDone = false;

  if (deviceELM327.nb_rx_state == ELM_SUCCESS) {
    DBG_PRINTLN(pidName + ": " + value);
    readDone = true;
  }
  else if (deviceELM327.nb_rx_state != ELM_GETTING_MSG) {
    DBG_PRINTLN(pidName);
    DBG_CALL(deviceELM327.printError());
    readDone = true;
  }
  
  return readDone;
}

int32_t ELM327Manager::readRegenerationStatus() {
  return deviceELM327.processPID(0x22, 0x3274, 1, 1, 100.0 / 255.0);
}

int32_t ELM327Manager::readKmsSinceDpf() {
  return deviceELM327.processPID(0x22, 0x3277, 1, 3);
}

int32_t ELM327Manager::readDpfDirtLevel() {
  return deviceELM327.processPID(0x22, 0x3275, 1, 1);
}

// Blocking. Call it only when isDtcReadDue(): a new command would abort a PID query still waiting for its response
void ELM327Manager::readDTCCodes() {
  bool success = deviceELM327.sendCommand_Blocking("03") == ELM_SUCCESS && parseDTCCodes(deviceELM327.payload);

  // After a failure keep the codes already known and try again soon
  lastDtcReadMs = millis();
  nextDtcReadDelayMs = success ? DTC_CHECK_INTERVAL_MS : DTC_RETRY_INTERVAL_MS;
  DBG_PRINTLN("DTC read " + String(success ? "ok" : "failed") + ", count: " + String(dtcCount));
}

// Response on CAN: "43", number of codes (2 hex digits), then 4 hex digits for each code.
// ELM327::currentDTCCodes() is not used because it expects 8 digits for each code and skips half of them.
bool ELM327Manager::parseDTCCodes(const char* response) {

  const char* data = strstr(response, "43");
  if (data == NULL || strlen(data) < 4) {
    return false;
  }

  char countDigits[3] = {data[2], data[3], '\0'};
  unsigned int count = strtoul(countDigits, NULL, 16);
  data += 4;
  if (strlen(data) < count * 4) {
    return false;
  }

  count = min(count, (unsigned int)DTC_MAX_CODES);
  for (unsigned int i = 0; i < count; i++, data += 4) {
    char firstDigit[2] = {data[0], '\0'};
    unsigned int first = strtoul(firstDigit, NULL, 16);

    // The first digit holds the system (2 bits) and the first number of the code (2 bits)
    dtcCodes[i][0] = "PCBU"[first >> 2];
    dtcCodes[i][1] = '0' + (first & 3);
    memcpy(&dtcCodes[i][2], data + 1, 3);
    dtcCodes[i][5] = '\0';
  }

  // Last, because the display task reads the codes up to this count
  dtcCount = count;
  return true;
}

uint8_t ELM327Manager::getDTCCount() {
  return dtcCount;
}

const char* ELM327Manager::getDTCCode(int index) {
  if (index < 0 || index >= DTC_MAX_CODES) return "";
  return dtcCodes[index];
}

bool ELM327Manager::isDtcReadDue() {
  return !isPidQueryPending && (millis() - lastDtcReadMs >= nextDtcReadDelayMs);
}


/*


Altri da provare
"Accumulo di fuliggine DPF Astra-J","Fuliggine DPF","223275","A","0","100","%","7E0"
"Distanza Astra-J dopo l'ultima sostituzione DPF","Dis.ultima sostituzione DPF","223276","A*65536+B*256+C","0","100000","km","7E0"
"Distanza Astra-J dall'ultima rigenerazione DPF","Dist.DPF reg","223277","A*65536+B*256+C","0","100000","km","7E0"
"Stato di rigenerazione Astra-J DPF","Stato DPF","223274","A*100/255","0","100","%","7E0"
"Temperatura media di ingresso DPF Astra-J durante la rigenerazione","Ingresso DPF temp","223279","A*5-40","-40","1235","grado C","7E0" 
"Durata media di rigenerazione DPF Astra-J","Aver.dur.DPF","22327A","A*256+B","0","65535","S","7E0"
"Contatore rigenerazioni interrotte DPF Astra-J","Coun.inter.DPF","223047","A*256+B","0","65535","conteggi","7E0"

PID: 223278
Voller Name: Durchschnittliche Distanz zwischen Reerationen
Abkürzung: Avg Dist between Regenerations
Maximum: 10000
Gerätetyp: km
Gleichung: (((A<8)+B )<8)+C

PID: 223279
Nome completo: temperatura DPF stimata
Abbreviazione: Temp. DPF
Massimo: 1000,0
Tipo di dispositivo °C
Equazione: A*5-40
Il valore era costante a 132 (132*5 -40 = 620) prima della combustione, poi costante a 121 (121*5-40 = 565). Il valore per "Temperatura catalizzatore (banco 1 sensore 2)" era 580 - 620°C durante la cottura. Devo tenere d'occhio una cosa.



*/

//int32_t v;
  //v = deviceELM327.processPID(SERVICE_22, 0x3278, 1, 1);
  //elm327ReadFloatData("0x3278", v, ""); // 53 km (Avg Dist between Regenerations)

  //v = deviceELM327.processPID(SERVICE_22, 0x3279, 1, 1, 5, -40);
  //elm327ReadFloatData("0x3279", v, ""); // 535 C°()

  //v = deviceELM327.processPID(SERVICE_22, 0x327A, 1, 1);
  //elm327ReadFloatData("0x327A", v, ""); // 509 s(Durata media di rigenerazione DPF)

  //v = deviceELM327.processPID(SERVICE_22, 0x3047, 1, 1);
  //elm327ReadFloatData("0x3047", v, ""); // non ritorna nulla (Contatore rigenerazioni interrotte DPF)