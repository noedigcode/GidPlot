#include "DeriveColumnDialog.h"
#include "ui_DeriveColumnDialog.h"

#include <QMessageBox>

DeriveColumnDialog::DeriveColumnDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::DeriveColumnDialog)
{
    ui->setupUi(this);
}

DeriveColumnDialog::~DeriveColumnDialog()
{
    delete ui;
}

void DeriveColumnDialog::show(CsvPtr csv, int colIndex)
{
    mCsv = csv;
    mColIndex = colIndex;

    // Reset GUI
    QString heading = csv->matrix->heading(colIndex);
    ui->label_info->setText(QString("Derive new column from \"%1\"").arg(heading));

    ui->radioButton_offset_fixed->setChecked(true);
    ui->lineEdit_offset_fixed->setText("0");
    ui->lineEdit_offset_index->setText("0");

    ui->radioButton_scale_fixed->setChecked(true);
    ui->lineEdit_scale_fixed->setText("1");

    ui->lineEdit_name->setText(heading + " derived");

    QDialog::show();
}

void DeriveColumnDialog::on_lineEdit_offset_index_textChanged(const QString &text)
{
    IndexResult r = indexFromText(text);

    QString valText;
    if (r.valid) {
        double value = -mCsv->matrix->dataColumn(mColIndex).value(r.index);
        valText = QString::number(value, 'f', QLocale::FloatingPointShortest);
    } else {
        valText = r.errorString;
    }

    ui->lineEdit_offset_fixed->setText(valText);
}

void DeriveColumnDialog::on_radioButton_offset_index_toggled(bool checked)
{
    if (checked) {
        on_lineEdit_offset_index_textChanged(ui->lineEdit_offset_index->text());
    }
}

void DeriveColumnDialog::on_pushButton_cancel_clicked()
{
    hide();
}

void DeriveColumnDialog::on_pushButton_derive_clicked()
{
    double offset = 0;
    if (ui->radioButton_offset_fixed->isChecked()) {
        bool ok = false;
        offset = ui->lineEdit_offset_fixed->text().toDouble(&ok);
        if (!ok) {
            QMessageBox::critical(this, "Invalid Offset", "Offset value could not be converted to a number.");
            return;
        }
    } else {
        IndexResult r = indexFromText(ui->lineEdit_offset_index->text());
        if (!r.valid) {
            QMessageBox::critical(this, "Invalid Offset Index", "Invalid offset index: " + r.errorString);
            return;
        }
        offset = -mCsv->matrix->dataColumn(mColIndex).value(r.index);
    }

    double scale = 1.0;
    if (ui->radioButton_scale_fixed->isChecked()) {
        bool ok = false;
        scale = ui->lineEdit_scale_fixed->text().toDouble(&ok);
        if (!ok) {
            QMessageBox::critical(this, "Invalid Scale", "Scale value could not be converted to a number.");
            return;
        }
    }

    QVector<double> col = mCsv->matrix->dataColumn(mColIndex);

    // Operating directly on data() is faster than using col[i] in the loop.
    double* data = col.data();
    for (int i = 0; i < col.size(); i++) {
        data[i] = (data[i] + offset) * scale;
    }

    mCsv->matrix->addColumn(col, ui->lineEdit_name->text());
    emit addedNewColumn(mCsv->matrix->colCount() - 1);

    hide();
}

DeriveColumnDialog::IndexResult DeriveColumnDialog::indexFromText(QString text)
{
    IndexResult ret;

    bool ok = false;
    int index = text.toInt(&ok);

    if (ok) {
        int n = mCsv->matrix->rowCount();
        if (index < 0) { index = n + index; } // Negative index counts from end

        if ((index < 0) || (index >= n)) {
            ret.valid = false;
            ret.errorString = QString("Index out of bounds: 0-%1").arg(n);
        } else {
            ret.valid = true;
            ret.index = index;
        }
    } else {
        ret.valid = false;
        ret.errorString = "Could not convert index text to integer";
    }

    return ret;
}

