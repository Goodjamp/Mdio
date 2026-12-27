#include "dialogconnectionsettings.h"
#include "ui_dialogconnectionsettings.h"
#include <QRegularExpression>
#include <QValidator>
#include <QMessageBox>
#include <QDebug>
#include <QByteArray>

#include "SwDefSettings.h"
#include "mdio.h"

#define VALUE_IN_RANGE(value, min, max)    (((value) >= (min)) && ((value) <= (max)))

void DialogConnectionSettings::getSettingsFromJson()
{
    ui->cbBaudRate->addItems(SwDefSettings::getBrListString());
    ui->cbParity->addItems(SwDefSettings::getParityListString());
    ui->cbStopBits->addItems(SwDefSettings::getStopBitListString());
}

DialogConnectionSettings::DialogConnectionSettings(UserSettingsList currentSettings,
                                                   QWidget *parent) :
    QDialog(parent),
    ui(new Ui::DialogConnectionSettings)
{
    ui->setupUi(this);

    ui->cbPort->addItems(Communication::getPortsList());
    getSettingsFromJson();

    ui->cbPort->setCurrentText(currentSettings.port);
    ui->cbBaudRate->setCurrentText(currentSettings.br);
    ui->cbParity->setCurrentText(currentSettings.parity);
    ui->cbStopBits->setCurrentText(currentSettings.stopBits);
    ui->leAddress->setText(currentSettings.address);
    ui->leSilentInterval->setText(currentSettings.silentInterval);
    ui->leReplyTimeout->setText(currentSettings.replyTimeout);
    ui->leMonPeriod->setText(currentSettings.monitorPeriod);

    setWindowTitle("Параметри з'єднання з ПК");
    ui->leAddress->setValidator(new QRegularExpressionValidator((QRegularExpression)"\\d{1,3}", this));
    ui->leSilentInterval->setValidator(new QRegularExpressionValidator((QRegularExpression)"\\d{1,3}", this));
    ui->leReplyTimeout->setValidator(new QRegularExpressionValidator((QRegularExpression)"\\d{1,4}", this));
    ui->leMonPeriod->setValidator(new QRegularExpressionValidator((QRegularExpression)"\\d{1,4}", this));

    connect(ui->leAddress, &QLineEdit::editingFinished, this, &DialogConnectionSettings::leAddressEditFinish);
    connect(ui->leAddress, &QLineEdit::textEdited, this, &DialogConnectionSettings::leAddressEdited);

    connect(ui->leSilentInterval, &QLineEdit::textEdited, this, &DialogConnectionSettings::leSilentIntervalEdited);
    connect(ui->leReplyTimeout, &QLineEdit::textEdited, this, &DialogConnectionSettings::leReplyTimeoutEdited);

    using ::operator|;
    setWindowFlags(Qt::CustomizeWindowHint | Qt::WindowTitleHint);

    ui->cbPort->installEventFilter(this);
}

bool DialogConnectionSettings::eventFilter(QObject *watched, QEvent *event) {
    if (watched == ui->cbPort && event->type() == QEvent::MouseButtonPress) {
        ui->cbPort->clear();

        QStringList ports = Communication::getPortsList();

        std::sort(ports.begin(), ports.end(),
                  [](const QString &a, const QString &b)
                  {
                      return a.sliced(3).toInt() < b.sliced(3).toInt();
                  });
        ui->cbPort->addItems(ports);
    }
    return false;
}


void DialogConnectionSettings::leAddressEditFinish()
{
    Mdio::verifyAndModifyNumber(ui->leAddress, 1, 255, 1);
}

void DialogConnectionSettings::leAddressEdited(const QString &text)
{
    (void)text;

    Mdio::verifyNumber(ui->leAddress, 1, 247);
}

void DialogConnectionSettings::leSilentIntervalEdited(const QString &text) {
    (void)text;

    Mdio::verifyNumber(ui->leSilentInterval, SwDefSettings::getSilentIntervalMinPc().toInt(),
                       SwDefSettings::getSilentIntervalMaxPc().toInt());
}

void DialogConnectionSettings::leReplyTimeoutEdited(const QString &text) {
    (void)text;

    Mdio::verifyNumber(ui->leReplyTimeout, SwDefSettings::getTimeoutReplyMinPc().toInt(),
                       SwDefSettings::getTimeoutReplyMaxPc().toInt());
}


DialogConnectionSettings::~DialogConnectionSettings()
{
    delete ui;
}

void DialogConnectionSettings::customClose()
{
    this->close();
}

void DialogConnectionSettings::errorMessage(QString headr, QString detailed)
{
    QMessageBox *errorAddressMessage = new QMessageBox(QMessageBox::Critical,
                                                       headr,
                                                       detailed,
                                                       QMessageBox::Ok,
                                                       this);
    errorAddressMessage->setWindowIcon((QIcon)":/Resources/CompanyIcon.png");
    errorAddressMessage->show();
}

void DialogConnectionSettings::on_pbApply_clicked()
{
    if (ui->leAddress->text().toUInt() > 255) {
        QMessageBox *errorAddressMessage = new QMessageBox(QMessageBox::Warning,
                                                           "Помилка адреси пристрою",
                                                           "Адреса пристрою має бути < 255",
                                                           QMessageBox::Ok,
                                                           this);
        errorAddressMessage->setWindowIcon((QIcon)":/Resources/CompanyIcon.png");
        errorAddressMessage->show();
    } else {
        UserSettingsList currentSettings;

        if (VALUE_IN_RANGE(ui->leReplyTimeout->text().toInt(),
                           SwDefSettings::getTimeoutReplyMinPc().toInt(),
                           SwDefSettings::getTimeoutReplyMaxPc().toInt())
                           == false) {
            errorMessage("Помилка конфігурації",
                         "Час таймаут повинен бути в діапазоні ["
                             + SwDefSettings::getTimeoutReplyMinPc()
                         + "-"
                             + SwDefSettings::getTimeoutReplyMaxPc()
                         + "] мс");
            return;
        }

        if (VALUE_IN_RANGE(ui->leSilentInterval->text().toInt(),
                           SwDefSettings::getSilentIntervalMinPc().toInt(),
                           SwDefSettings::getSilentIntervalMaxPc().toInt())
                           == false) {
            errorMessage("Помилка конфігурації",
                         "Час тиші повинено бути в діапазоні ["
                             + SwDefSettings::getSilentIntervalMinPc()
                         + "-"
                             + SwDefSettings::getSilentIntervalMaxPc()
                         + "] мс");
            return;
        }

        currentSettings.port = ui->cbPort->currentText();
        currentSettings.parity = ui->cbParity->currentText();
        currentSettings.stopBits = ui->cbStopBits->currentText();
        currentSettings.br = ui->cbBaudRate->currentText();
        currentSettings.address = ui->leAddress->text();
        currentSettings.replyTimeout = ui->leReplyTimeout->text();
        currentSettings.silentInterval = ui->leSilentInterval->text();
        currentSettings.monitorPeriod = ui->leMonPeriod->text();

        emit applySettings(currentSettings);

        this->customClose();
    }
}

void DialogConnectionSettings::on_pbClose_clicked()
{
    this->customClose();
}

void DialogConnectionSettings::on_byDefault_clicked()
{
    ui->cbBaudRate->setCurrentText(SwDefSettings::getBrDefaultString());
    ui->cbParity->setCurrentText(SwDefSettings::getParityDefault());
    ui->cbStopBits->setCurrentText(SwDefSettings::getStopBitsDefaultStr());
    ui->leAddress->setText(SwDefSettings::getAddressDefault());
    ui->leSilentInterval->setText(SwDefSettings::getSilentIntervalDefaultPc());
    ui->leReplyTimeout->setText(SwDefSettings::getTimeoutReplyDefaultPc());
    ui->leReplyTimeout->setText(SwDefSettings::getTimeoutReplyDefaultPc());
    ui->leMonPeriod->setText(SwDefSettings::getModbusMonPeriodDefault());
}
