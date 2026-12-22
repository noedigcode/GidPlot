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

    void show(CsvPtr csv, int colIndex, ValueFormat format);

signals:
    void setFormat(int colIndex, ValueFormat format);

private slots:
    void on_pushButton_cancel_clicked();
    void on_pushButton_apply_clicked();

    void on_comboBox_type_currentIndexChanged(int index);

private:
    Ui::ValueFormatDialog *ui;
    CsvPtr mCsv;
    int mColIndex = 0;

    const int CBPlainValue = 0;
    const int CBDateTime = 1;
    const int CBTimeRelative = 2;

    void setupComboBox();
    void fillDefaults();
};

#endif // VALUEFORMATDIALOG_H
