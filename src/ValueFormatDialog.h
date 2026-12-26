#ifndef VALUEFORMATDIALOG_H
#define VALUEFORMATDIALOG_H

#include "csv.h"
#include "plot.h"
#include "valueformat.h"

#include <QDialog>

namespace Ui {
class ValueFormatDialog;
}

class ValueFormatDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ValueFormatDialog(QWidget *parent = nullptr);
    ~ValueFormatDialog();

    void show(QString colName, int colIndex, ValueFormat format,
              QVector<double> sampleValues);

signals:
    void setFormat(int colIndex, ValueFormat format);

private slots:
    void on_pushButton_cancel_clicked();
    void on_pushButton_apply_clicked();
    void on_comboBox_type_currentIndexChanged(int index);

    void on_radioButton_significantDigits_toggled(bool checked);

    void on_spinBox_significantDigits_valueChanged(int value);

    void on_radioButton_fixed_toggled(bool checked);

    void on_spinBox_fixed_valueChanged(int value);

    void on_radioButton_shortestDouble_toggled(bool checked);

    void on_radioButton_dateTime_seconds_toggled(bool checked);

    void on_radioButton_dateTime_ms_toggled(bool checked);

    void on_comboBox_dateTime_format_currentTextChanged(const QString &text);

    void on_radioButton_time_seconds_toggled(bool checked);

    void on_radioButton_time_ms_toggled(bool checked);

    void on_comboBox_time_format_currentTextChanged(const QString &text);

private:
    Ui::ValueFormatDialog *ui;
    int mColIndex = 0;

    QVector<double> mSampleValues;
    ValueFormatter mFormatter;
    QStringList mFormattedSamples;
    void guiChangedUpdateSamples();
    bool blockGuiUpdates = false;

    const int CBPlainValue = 0;
    const int CBDateTime = 1;
    const int CBTimeRelative = 2;

    void setupComboBox();
    void fillDefaults();
    ValueFormat formatFromGui();

};

#endif // VALUEFORMATDIALOG_H
