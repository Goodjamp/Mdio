#ifndef B_H
#define B_H

#include <QElapsedTimer>
#include <QObject>
#include <QDebug>
#include <QThread>
#include <QMap>
#include "serialcommunication.h"
#include "modbusrtumaster.h"
#include "SwDefSettings.h"

#define CB_WRAP_1(CLASS,FUN)    std::bind(&CLASS::FUN, this, std::placeholders::_1)
#define CB_WRAP_2(CLASS,FUN)    std::bind(&CLASS::FUN, this, std::placeholders::_1, \
                                          std::placeholders::_2)
#define CB_WRAP_5(CLASS,FUN)    std::bind(&CLASS::FUN, this, std::placeholders::_1, \
                                          std::placeholders::_2, \
                                          std::placeholders::_3, \
                                          std::placeholders::_4, \
                                          std::placeholders::_5)
#define CALL_CB(x,...)        if (x != NULL) {x(__VA_ARGS__);}

#define TELESIGNAL_NUMBERS              4
#define TELESIGNAL_BINARY_NUMBERS       2
#define TELECONTRO_STATIC_NUMBERS       2
#define TELECONTROL_PULS_NUMBERS        1
#define TELECONTROL_TOTAL_NUMBERS       2
#define RESET_MAGIC_NUMBER              0X55FF
#define TELECONTROL_UNDEFINED           0xFFFF

#define STATUS_220_POS                  0
#define STATUS_EEPROM_ERROR_POS         1
#define STATUS_TRANSACTION_ERROR_POS    2

#define DAY_CON_POS                     0
#define DAY_CON_MASK                    31
#define MONTH_CON_POS                   5
#define MONTH_CON_MASK                  15
#define YEAR_CON_POS                    9
#define YEAR_CON_MASK                   127

#define STOP_BITS_POS                   0
#define STOP_BITS_MASK                  1
#define STOP_BITS_ONE                   0
#define STOP_BITS_TWO                   1

#define MAP_PARITY_POS                  8
#define MAP_PARITY_MASK                 3
#define MAP_PARITY_NONE                 0
#define MAP_PARITY_EVEN                 2
#define MAP_PARITY_ODD                  3

#define INVERS_SETTINGS_TI1_POS         0
#define INVERS_SETTINGS_TI2_POS         1
#define INVERS_SETTINGS_TI3_POS         2
#define INVERS_SETTINGS_TI4_POS         3

#define POWER_RELAY_MODE_OFFSET         2u
#define POWER_RELAY_MODE_MASK           3u

/*
 * Class B is a wrapper for the Modbus class + Communication class (A) implementation.
 * The Communication class implements access to the target interface: comm port,  Ethernet other.
 * In class B, we runing processing Mobuss class and the Communication class (A) on the
 * dedicated thread. Also, class B provides multithreading communication of the items
 * from the other threads  with  Modbus class + Communication class
 * The B class provides multithreading safe wrapping of the MB methods. See the example below:
 *
 * B method       B signal         A slot        MB method
 * fun1            fun1Sig        fun1Slot         fun1
 *
 */
class Communication : public SerialCommunication
{
    Q_OBJECT
private:
    /*
     * Added:
     * - Reg 0..3 state TC1-4 (4 valaue for each TS)
     * - reg 4 220 on the TS cirk
     * - reg 5 rezerv
     * - reg 6 flash error
     * - reg 7 flash clear
     * - reg 8 TC (telecontrol) demage: 1 - Relay coil fault, 2 - relay or key fault
     */
    typedef enum {
        /*
         * Tele control registers
         */
        ADDR_REG_TELE_CONTROL_1 = 519,
        ADDR_REG_TELE_CONTROL_2 = 523,
        ADDR_REG_TELE_CONTROL_3 = 524,

        /*
         * TS_BINARY_STAT containe the state of all Tele Signalisation on the one register.
         * Use function 3 or 4 to read this register.
         */
        ADDR_REG_TS_BINARY_STATE = 506,

        /*
         * settings registers
         */
        ADDR_REG_VERSION_FW = 0x03E8,
        ADDR_REG_DATE_CONFIGURATION = 0x03E9,

        /*
         * Communication settings
         */
        ADDR_REG_COMMUNICATION_BAUDRATE = 0x03EA,
        ADDR_REG_COMMUNICATION_SETTINGS = 0x03EB,
        ADDR_REG_COMMUNICATION_SILENTS_INTERVAL = 0x03EC,
        ADDR_REG_COMMUNICATION_REPLY_DELAY = 0x03ED,

        /*
         * Tele signal settings
         */
        ADDR_REG_TS_DEBOUNCE_DELAY = 0x03EE,
        ADDR_REG_TS_INVERSION_SETTINGS = 0x03EF,
        ADDR_REG_TS_BINARY_SWITCHING_TIME = 0x03F0,
        ADDR_REG_TS_BINATY_SWITCHING_SETTINGS = 0x03F1,

        /*
         * Tele control settings
         */
        ADDR_REG_TC_PULS_DURATION = 0x03F2,
        ADDR_REG_TC_ON_VALUE = 0x03F3,
        ADDR_REG_TC_OFF_VALUE = 0x03F4,

        /*
         * Reset device control
         */
        ADDR_REG_RESET = 0x03F5,

        /*
         * RC ADC res
         */
        ADDR_RC_ADC_OFF = 0x03F6,
        ADDR_RC_ADC_ON = 0x03F7,
    } AddrReg;

    typedef enum {
        ADDR_COIL_TC_1 = 506,
        ADDR_COIL_TC_2 = 507,
        ADDR_COIL_TC_3 = 508,
        ADDR_COIL_TC_4 = 509,

        ADDR_COIL_220_V_ERROR = 4,
        ADDR_COIL_NO_24_TC_ERROR = 5,
        ADDR_COIL_EEPROM_ERROR = 6,
        ADDR_COIL_EEPROM_CLEAR_ERROR = 7,
        ADDR_COIL_RELAY_ERROR = 8,
        ADDR_COIL_RC_AUX_ERROR = 9,
        ADDR_COIL_RC_AUX_SHORT_ERROR = 10,
    } AddrCoil;

public:
    Communication(){
        TcDescriptor descriptor;
        for(const auto &tcGroup: SwDefSettings::getTcDescriptor()) {
            for (const auto &tcItem: tcGroup.items) {
                descriptor.address = tcItem.address;
                descriptor.isTcOn =  tcItem.isOn;
                tcDescription.insert(tcItem.id, descriptor);
            }
        }
         mobusExectTimer.invalidate();
    };
    ~Communication(){}

    int getRxExeptionCnt() {return modbus->getRxExeptionCnt();};

private:
    template<typename FUN>
    ModbusRtuMaster::MbStatus modbusExec(FUN&& fun) {
        if (mobusExectTimer.isValid()) {
            while (mobusExectTimer.elapsed() < silentInterval) {
                QThread::msleep(1);
            }
        }
        ModbusRtuMaster::MbStatus res = fun();
        if (res == ModbusRtuMaster::MB_RX_EXEPTION
            || res == ModbusRtuMaster::MB_OK) {
            mobusExectTimer.start();
        } else {
            mobusExectTimer.invalidate();
        }
        return res;
    }

public:
    typedef enum {
        TELECONTROL_STATE_ON,
        TELECONTROL_STATE_OFF,
        TELECONTROL_STATE_UNDEFINED,
    } TelecontrolState;

    typedef struct {
        int configurationDay;
        int configurationMonth;
        int configurationYear;
        struct {
            int baudRate;
            SerialCommunication::SerialPortParity parity;
            SerialCommunication::SerialPortStopBits stopBits;
            int silentInterval;
            int replyDelay;
        } communication;
        struct {
            int debounsInterval;
            bool isInvers[TELESIGNAL_NUMBERS];
            int binaryTsSwitchingTime;
            bool isBinary[TELESIGNAL_BINARY_NUMBERS];
        } signalisation;
        struct {
            int pulsDuration;
            int onVal;
            int offVal;
            int rcAuxMode;
        } control;
    } SlaveConfiguration;

    typedef struct {
        bool error220;
        bool error24V;
        bool errorEeprom;
        bool errorEepromClear;
        bool errorRelayError;
        bool errorRcAux;
        bool errorRcAuxShort;
        bool signalisation[TELESIGNAL_NUMBERS];
        bool signalisationBinary[TELESIGNAL_NUMBERS];
        QMap<int, int> control;
        unsigned int resRcAdcOn;
        unsigned int resRcAdcOff;
    } SlaveState;

    typedef struct {
        int fwVersion;
        int configurationDay;
        int configurationMonth;
        int configurationYear;
    } MetaInformation;

private:
    QElapsedTimer mobusExectTimer;
    QThread *communicationThread;
    ModbusRtuMaster *modbus;
    struct TcDescriptor {
        int address;
        bool isTcOn;
    };
    QMap<int, TcDescriptor> tcDescription;
    unsigned int valOn;
    unsigned int valOff;
    int silentInterval;

    /*
     * The constructor of const non-POD members called
     * on the moment of creating  current class
     */
    const QMap<int, SerialCommunication::SerialPortParity> parityMbToSerialLUT{
          {MAP_PARITY_NONE, SerialCommunication::NONE},
          {MAP_PARITY_EVEN, SerialCommunication::EVEN},
          {MAP_PARITY_ODD, SerialCommunication::ODD}
        };

    const QMap<int, SerialCommunication::SerialPortStopBits> stopBitsMbToSerialLUT{
          {STOP_BITS_ONE, SerialCommunication::ONE},
          {STOP_BITS_TWO, SerialCommunication::TWOO}
        };


public slots:
    /*
     * The startCommunication slot is used to init the variable on the context of dedicated
     * thread on the moment of start thread
     */
    void startCommunication(void) {
        modbus = new ModbusRtuMaster();
        connect(modbus, &ModbusRtuMaster::rxExeption, this, &Communication::mbRxExeption);
    }

    /*
     * The groupe of slots to comunicate with device
     */
    void connectSlaveSlot(std::function<void(bool result)> cb,
                          QString port, int baudRate,
                          SerialCommunication::SerialPortParity parity,
                          SerialCommunication::SerialPortStopBits stopBits,
                          int readReplyTimeoute, int silentInterval);
    void disconnectSlaveSlot(void);
    void writeConfigurationSlot(std::function<void(bool result)> cb,
                                int slaveAddress, SlaveConfiguration configuration);
    void readConfigurationSlot(std::function<void(bool result, SlaveConfiguration settings)> cb,
                               int slaveAddress);
    void readMetaInformationSlot(std::function<void(bool result, MetaInformation metaInformation)> cb,
                                 int slaveAddress);
    void reloadSlot(std::function<void(bool result)> cb,
                    int slaveAddress);
    void readStateSlot(std::function<void(bool result, SlaveState state)> cb,
                       int slaveAddress);
    void setTeleControlSlot(std::function<void(bool result)> cb, int id, int slaveAddress, bool fun5);
    void setTeleControlPulsSlot(std::function<void(bool result)> cb,
                                int slaveAddress, unsigned int val, bool fun5);
    void setTeleControlValues(unsigned int valOnIn, unsigned int valOffIn) {
        valOn = valOnIn;
        valOff = valOffIn;
    }

signals:
    void mbRxExeption(int exeption);
};

#endif // B_H
