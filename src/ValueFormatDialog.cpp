#include "ValueFormatDialog.h"
#include "ui_ValueFormatDialog.h"

ValueFormatDialog::ValueFormatDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ValueFormatDialog)
{
    ui->setupUi(this);

    setupComboBox();
    on_comboBox_type_currentIndexChanged(ui->comboBox_type->currentIndex());
}

ValueFormatDialog::~ValueFormatDialog()
{
    delete ui;
}

void ValueFormatDialog::show(CsvPtr csv, int colIndex, ValueFormat format)
{
    mCsv = csv;
    mColIndex = colIndex;

    fillDefaults();

    switch (format.format) {
    case ValueFormat::PlainValueSignificantDigits:
        ui->comboBox_type->setCurrentIndex(CBPlainValue);
        ui->radioButton_significantDigits->setChecked(true);
        ui->spinBox_significantDigits->setValue(format.accuracy);
        break;
    case ValueFormat::PlainValueFixedAccuracy:
        ui->comboBox_type->setCurrentIndex(CBPlainValue);
        ui->radioButton_fixed->setChecked(true);
        ui->spinBox_fixed->setValue(format.accuracy);
        break;
    case ValueFormat::PlainValueShortestDouble:
        ui->comboBox_type->setCurrentIndex(CBPlainValue);
        ui->radioButton_shortestDouble->setChecked(true);
        break;
    case ValueFormat::DateTime:
        ui->comboBox_type->setCurrentIndex(CBDateTime);
        ui->comboBox_dateTime_format->setCurrentText(format.formatString);
        ui->radioButton_dateTime_seconds->setChecked(!format.valueInMs);
        ui->radioButton_dateTime_ms->setChecked(format.valueInMs);
        break;
    case ValueFormat::TimeRelative:
        ui->comboBox_type->setCurrentIndex(CBTimeRelative);
        ui->comboBox_time_format->setCurrentText(format.formatString);
        ui->radioButton_time_seconds->setChecked(!format.valueInMs);
        ui->radioButton_time_ms->setChecked(format.valueInMs);
        break;
    }

    QDialog::show();
}

void ValueFormatDialog::on_pushButton_cancel_clicked()
{
    hide();
}

void ValueFormatDialog::on_pushButton_apply_clicked()
{
    ValueFormat f;
    if (ui->comboBox_type->currentIndex() == CBPlainValue) {

        if (ui->radioButton_significantDigits->isChecked()) {

            f.format = ValueFormat::PlainValueSignificantDigits;
            f.accuracy = ui->spinBox_significantDigits->value();

        } else if (ui->radioButton_fixed->isChecked()) {

            f.format = ValueFormat::PlainValueFixedAccuracy;
            f.accuracy = ui->spinBox_fixed->value();

        } else {

            f.format = ValueFormat::PlainValueShortestDouble;

        }

    } else if (ui->comboBox_type->currentIndex() == CBDateTime) {

        f.format = ValueFormat::DateTime;
        f.formatString = ui->comboBox_dateTime_format->currentText();
        f.valueInMs = ui->radioButton_dateTime_ms->isChecked();

    } else if (ui->comboBox_type->currentIndex() == CBTimeRelative) {

        f.format = ValueFormat::TimeRelative;
        f.formatString = ui->comboBox_time_format->currentText();
        f.valueInMs = ui->radioButton_time_ms->isChecked();

    }

    emit setFormat(mColIndex, f);

    hide();
}

void ValueFormatDialog::setupComboBox()
{
    QComboBox* cb = ui->comboBox_type;
    cb->clear();
    cb->addItems({
        "Plain Value",
        "Date/Time",
        "Time (Relative)"
    });
}

void ValueFormatDialog::fillDefaults()
{
    ui->spinBox_significantDigits->setValue(6);
    ui->spinBox_fixed->setValue(3);
    ui->comboBox_dateTime_format->setCurrentIndex(0);
    ui->comboBox_time_format->setCurrentIndex(0);
}

void ValueFormatDialog::on_comboBox_type_currentIndexChanged(int index)
{
    if (index == CBPlainValue) {
        ui->stackedWidget->setCurrentWidget(ui->page_plainValue);
    } else if (index == CBDateTime) {
        ui->stackedWidget->setCurrentWidget(ui->page_dateTime);
    } else if (index == CBTimeRelative) {
        ui->stackedWidget->setCurrentWidget(ui->page_time);
    }
}

