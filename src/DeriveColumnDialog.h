#ifndef DERIVECOLUMNDIALOG_H
#define DERIVECOLUMNDIALOG_H

#include "csv.h"

#include <QDialog>

namespace Ui {
class DeriveColumnDialog;
}

class DeriveColumnDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DeriveColumnDialog(QWidget *parent = nullptr);
    ~DeriveColumnDialog();

    void show(CsvPtr csv, int colIndex);

signals:
    void addedNewColumn(int index);

private slots:
    void on_lineEdit_offset_index_textChanged(const QString &text);
    void on_radioButton_offset_index_toggled(bool checked);

    void on_pushButton_cancel_clicked();

    void on_pushButton_derive_clicked();

private:
    Ui::DeriveColumnDialog *ui;

    CsvPtr mCsv;
    int mColIndex = 0;

    struct IndexResult {
        bool valid = false;
        int index = 0;
        QString errorString;
    };
    IndexResult indexFromText(QString text);
};

#endif // DERIVECOLUMNDIALOG_H
