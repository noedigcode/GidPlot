/******************************************************************************
 *
 * This file is part of GidPlot.
 * Copyright (C) 2024 Gideon van der Kolf
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *****************************************************************************/

#ifndef TABLEWIDGET_H
#define TABLEWIDGET_H

#include "csv.h"
#include "DeriveColumnDialog.h"
#include "ValueFormatDialog.h"

#include <QMenu>
#include <QWidget>
#include <QTableWidgetItem>
#include <QTreeWidget>


namespace Ui {
class TableWidget;
}

class TableWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TableWidget(QWidget *parent = 0);
    ~TableWidget();

    void setData(CsvPtr csv);
    void setAddToPlotButtonEnabled(bool enabled);

signals:
    void plot(bool newPlot, int ixcol, QList<int> iycols,
              QMap<int, ValueFormat> colFormats, Range range, bool stacked);
    void mapPlot(bool newPlot, int ixcol, int iycol, Range range);

private:
    Ui::TableWidget *ui;

    CsvPtr mCsv;

    // Table
private:
    void setupTableWidget();
    void updateTableWidgetFromCsv();
    void loadVisibleRows();
    void loadRows(int from, int to);
    QList<int> selectedTableWidgetColumns();
private slots:
    void onTableWidgetScrolled();

private:
    enum ErrorType {All, ValueError, ExcessCols, InsufCols};
    void showNextError(ErrorType errorType, bool nextNotPrev);

    // Columns tree widget
private:
    struct ColSelection
    {
        QList<int> xcols;
        QList<int> ycols;
    };
    ColSelection getColumnsSelection();
    QList<int> getTreeWidgetTopLevelItemSelection(QTreeWidget* treeWidget);

    void selectXCol(int colIndex);
    void selectYCol(int colIndex);

    QList<QCheckBox*> xColCheckBoxes;
    QList<QCheckBox*> yColCheckBoxes;
    void setupColumnsTreeWidget();
    void addColumnToPickerWidgets(QString heading);
    void checkDefaultColumns();
private slots:
    void onXColCheckBoxToggled(QCheckBox* checkBox, bool checked);
    void onYColCheckBoxToggled(QCheckBox* checkBox, bool checked);

private:
    bool mAddToPlotButtonEnabled = true;
    void updateButtonsEnabled();

    void emitPlot(bool newPlot, bool stacked);
    void emitMapPlot(bool newPlot);

    bool firstShow = true;
    void showEvent(QShowEvent *event);
    void resizeEvent(QResizeEvent* event);
    bool eventFilter(QObject *watched, QEvent *event);

    // Ranges
private:
    void setupRangeComboBox();
    void updateRangesFromCsv();
    QMap<int, RangePtr> comboBoxRangeMap;
    int comboBoxAllIndex = 0;
    int comboBoxCustomIndex = 1;
    Range allRange;
    void addRangeToComboBoxAndMap(RangePtr range);
    void setRange(RangePtr range);
    Range getRange();
private slots:
    void onRangeAdded(RangePtr range);

    // Derive columns
private:
    DeriveColumnDialog mDeriveColumnDialog;
    void setupDeriveColumnDialog();
private slots:
    void onNewColumnAdded(int index);

    // Column format
private:
    ValueFormatDialog mFormatDialog;
    QMap<int, ValueFormat> mColFormatMap;
    QMap<int, int> mColUpdateCount;
    void setupFormatDialog();
private slots:
    void onColumnFormatSet(int colIndex, ValueFormat format);

    // General widget slots
private slots:
    void on_toolButton_errors_value_prev_clicked();
    void on_toolButton_errors_value_next_clicked();
    void on_toolButton_errors_insufCols_prev_clicked();
    void on_toolButton_errors_insufCols_next_clicked();
    void on_toolButton_errors_excessCols_prev_clicked();
    void on_toolButton_errors_excessCols_next_clicked();
    void on_toolButton_errors_total_prev_clicked();
    void on_toolButton_errors_total_next_clicked();
    void on_pushButton_addToPlot_clicked();
    void on_treeWidget_cols_y_itemSelectionChanged();
    void on_comboBox_range_currentIndexChanged(int index);
    void on_lineEdit_range_textEdited(const QString &arg1);
    void on_action_New_Plot_triggered();
    void on_action_Logic_Stacked_Plot_triggered();
    void on_action_Map_Plot_triggered();
    void on_pushButton_deriveNewColumn_clicked();
    void on_pushButton_setColumnFormat_clicked();
    void on_lineEdit_filterTreeWidgetCols_textChanged(const QString &text);
    void on_pushButton_clearYColSelection_clicked();
    void on_toolButton_check_all_selected_ycols_clicked();
    void on_tableWidget_itemSelectionChanged();
};

#endif // TABLEWIDGET_H
