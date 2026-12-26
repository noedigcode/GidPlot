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

#include "tablewidget.h"
#include "ui_tablewidget.h"

#include "utils.h"

#include <QFileInfo>
#include <QScrollBar>
#include <QDebug>

TableWidget::TableWidget(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::TableWidget)
{
    ui->setupUi(this);

    setupTableWidget();
    setupDeriveColumnDialog();
    setupFormatDialog();
    setupRangeComboBox();

    ui->tabWidget->setCurrentWidget(ui->tab_plot);
    updateButtonsEnabled();

    // New plot button menu
    QMenu* menu = new QMenu(this);
    menu->addAction(ui->action_New_Plot);
    menu->addAction(ui->action_Logic_Stacked_Plot);
    menu->addAction(ui->action_Map_Plot);
    ui->toolButton_newPlot->setMenu(menu);
    ui->toolButton_newPlot->setDefaultAction(ui->action_New_Plot);

    setupColumnsTreeWidget();

    ui->lineEdit_filterTreeWidgetCols->installEventFilter(this);
    ui->treeWidget_cols_y->installEventFilter(this);
}

TableWidget::~TableWidget()
{
    delete ui;
}

void TableWidget::setData(CsvPtr csv)
{
    mCsv = csv;
    if (!mCsv) { return; }
    MatrixPtr mat = csv->matrix;

    // Fill column picker widgets
    foreach (QString heading, mat->getHeadingsForExistingColumns()) {
        addColumnToPickerWidgets(heading);
    }
    checkDefaultColumns();

    // Update table widget
    updateTableWidgetFromCsv();
    loadVisibleRows();

    updateRangesFromCsv();

    // Update dataset/file info in GUI

    ui->lineEdit_filename->setText(csv->fileInfo.filename);
    ui->label_loadtime->setText(QString("Loaded in %1 s")
                                    .arg(csv->importInfo.timeSecs));
    ui->label_filesize->setText(QLocale().formattedDataSize(
        QFileInfo(csv->fileInfo.filename).size()));
    ui->label_colsrows->setText(QString("%1 columns, %2 rows")
                                    .arg(mat->colCount())
                                    .arg(mat->rowCount()));

    ui->label_errors_total->setText(QString("%1 errors").arg(mat->errorCount()));
    ui->label_errors_value->setText(QString("%1 value errors")
                                    .arg(mat->valueConversionErrorCount()));
    ui->label_errors_excessCols->setText(QString("%1 excess column errors")
                                         .arg(mat->excessColsErrorCount()));
    ui->label_errors_insufCols->setText(QString("%1 insufficient column errors")
                                        .arg(mat->insufficientColsErrorCount()));
}

void TableWidget::setAddToPlotButtonEnabled(bool enabled)
{
    mAddToPlotButtonEnabled = enabled;
    updateButtonsEnabled();
}

void TableWidget::setupTableWidget()
{
    connect(ui->tableWidget->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &TableWidget::onTableWidgetScrolled);
}

void TableWidget::updateTableWidgetFromCsv()
{
    if (!mCsv) { return; }
    MatrixPtr mat = mCsv->matrix;

    QTableWidget* w = ui->tableWidget;

    // If the table already contains a lot of cells, it could take quite long
    // when calling setRowCount()/setColumnCount().
    // Instead, it's faster to just set rows and columns to zero first, then
    // start again by setting the desired counts.
    w->setRowCount(0);
    w->setColumnCount(0);

    w->setRowCount(mat->rowCount());
    w->setColumnCount(mat->colCount());
    w->setHorizontalHeaderLabels(mat->getHeadingsForExistingColumns());
}

void TableWidget::onRangeAdded(RangePtr range)
{
    addRangeToComboBoxAndMap(range);
}

void TableWidget::loadVisibleRows()
{
    QTableWidget* w = ui->tableWidget; // Shorthand

    if (w->rowCount() == 0) { return; }
    int visibleCount = w->viewport()->height() / w->rowHeight(0);
    int rowFirst = w->verticalScrollBar()->value();
    int rowLast = rowFirst + visibleCount;

    loadRows(rowFirst, rowLast);
}

void TableWidget::loadRows(int from, int to)
{
    if (!mCsv) { return; }
    MatrixPtr mat = mCsv->matrix;
    QTableWidget* w = ui->tableWidget;

    to = qMin(to, mat->rowCount() - 1);

    for (int icol = 0; icol < mat->colCount(); icol++) {

        const QVector<double>& col = mat->dataColumn(icol);
        const QVector<Matrix::MetaData>& metaCol = mat->metadataColumn(icol);
        ValueFormatter formatter(mColFormatMap.value(icol));
        int colUpdateCount = mColUpdateCount.value(icol);

        for (int irow = from; irow <= to; irow++) {

            QTableWidgetItem* cell = w->item(irow, icol);
            // Skip cells that are already up to date
            if (cell && cell->data(Qt::UserRole).toInt() == colUpdateCount) { continue; }

            QString text = formatter.formatted(col[irow]);

            if (!cell) {
                cell = new QTableWidgetItem(text);
                cell->setFlags(cell->flags() & ~Qt::ItemIsEditable);
                Matrix::MetaData md = metaCol[irow];
                if (md.hasError()) {
                    cell->setBackgroundColor(Qt::red);
                    cell->setToolTip(md.errorString());
                }
                w->setItem(irow, icol, cell);
            } else {
                cell->setText(text);
            }
            cell->setData(Qt::UserRole, colUpdateCount);

        }
    }
}

QList<int> TableWidget::selectedTableWidgetColumns()
{
    QList<int> columnIndexes;
    QList<QTableWidgetSelectionRange> ranges = ui->tableWidget->selectedRanges();
    foreach (QTableWidgetSelectionRange range, ranges) {
        for (int i = range.leftColumn(); i <= range.rightColumn(); i++) {
            columnIndexes.append(i);
        }
    }
    return columnIndexes;
}

void TableWidget::checkDefaultColumns()
{
    if (!mCsv) { return; }
    MatrixPtr mat = mCsv->matrix;

    // X-axis selection
    // If there are <= 2 columns (including index), select index column (0) for x-axis,
    // Otherwise try to select a column that looks like time for x-axis,
    // otherwise first column (index 1) if there are more than 1 columns

    QStringList headings = mat->getHeadingsForExistingColumns();

    int iSelect = (headings.count() <= 2) ? 0 : 1;

    if (headings.count() > 2) {
        int iExact = -1;
        int iContain = -1;
        for (int i = 0; i < headings.count(); i++) {
            Utils::Match match = Utils::looksLikeTimeTitle(mat->heading(i));
            if (match == Utils::ExactMatch) {
                iExact = i;
                break;
            }
            if ((match == Utils::ContainsMatch) && (iContain < 0)) {
                iContain = i;
            }
        }

        if (iExact >= 0) {
            // Select exact match
            iSelect = iExact;
        } else if (iContain >= 0) {
            // Select semi match
            iSelect = iContain;
        }
    }
    selectXCol(iSelect);

    // Select something else for y-axis
    iSelect = (iSelect + 1) % mat->colCount();
    selectYCol(iSelect);
}

void TableWidget::onTableWidgetScrolled()
{
    loadVisibleRows();
}

void TableWidget::showNextError(ErrorType errorType, bool nextNotPrev)
{
    if (!mCsv) { return; }
    if (ui->tableWidget->columnCount() == 0) { return; }
    if (ui->tableWidget->rowCount() == 0) { return; }

    int istartrow = ui->tableWidget->currentRow();
    int istartcol = ui->tableWidget->currentColumn();

    int rowCount = mCsv->matrix->rowCount();
    int colCount = mCsv->matrix->colCount();

    if ((istartcol < 0) || (istartrow < 0)) {
        istartcol = 0;
        istartrow = 0;
    } else {
        if (nextNotPrev) {
            ++istartcol;
            if (istartcol >= colCount) {
                istartcol = 0;
                ++istartrow;
            }
        } else {
            --istartcol;
            if (istartcol < 0) {
                istartcol = colCount - 1;
                --istartrow;
            }
        }
    }

    bool found = false;
    int irow = istartrow;
    int icol = istartcol;
    int incr = nextNotPrev ? 1 : -1;
    for (irow = istartrow; (irow >= 0) && (irow < rowCount); irow += incr) {
        if (irow > istartrow) { istartcol = 0; }
        if (irow < istartrow) { istartcol = colCount - 1; }
        for (icol = istartcol; (icol >= 0) && (icol < colCount); icol += incr) {
            Matrix::MetaData md = mCsv->matrix->metadataColumn(icol)[irow];
            switch (errorType) {
            case All:
                found = md.hasError();
                break;
            case ValueError:
                found = md.valueConversionError;
                break;
            case ExcessCols:
                found = md.excessColsError;
                break;
            case InsufCols:
                found = md.insufficientColsError;
                break;
            }
            if (found) { break; }
        }
        if (found) { break; }
    }
    if (found) {
        ui->tableWidget->scrollToItem(ui->tableWidget->item(irow, icol));
        ui->tableWidget->setCurrentCell(irow, icol);
        ui->tableWidget->setFocus();
    }
}

TableWidget::ColSelection TableWidget::getColumnsSelection()
{
    ColSelection selection;

    for (int i = 0; i < xColCheckBoxes.count(); i++) {
        QCheckBox* cb = xColCheckBoxes.value(i);
        if (cb->isChecked()) {
            selection.xcols = {i};
            // Only allow one x column to be selected
            break;
        }
    }

    for (int i = 0; i < yColCheckBoxes.count(); i++) {
        QCheckBox* cb = yColCheckBoxes.value(i);
        if (cb->isChecked()) {
            selection.ycols.append(i);
        }
    }

    return selection;
}

QList<int> TableWidget::getTreeWidgetTopLevelItemSelection(QTreeWidget* treeWidget)
{
    QList<int> ret;
    for (int i = 0; i < treeWidget->topLevelItemCount(); ++i) {
        if (treeWidget->topLevelItem(i)->isSelected()) {
            ret.append(i);
        }
    }
    return ret;
}

void TableWidget::selectXCol(int colIndex)
{
    QCheckBox* cb = xColCheckBoxes.value(colIndex);
    if (cb) {
        cb->setChecked(true);
    }
}

void TableWidget::selectYCol(int colIndex)
{
    QCheckBox* cb = yColCheckBoxes.value(colIndex);
    if (!cb) { return; }
    cb->setChecked(true);
}

void TableWidget::setupColumnsTreeWidget()
{
    ui->treeWidget_cols_y->header()->setStretchLastSection(false);
    ui->treeWidget_cols_y->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    ui->treeWidget_cols_y->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    ui->treeWidget_cols_y->header()->setSectionResizeMode(0, QHeaderView::Stretch);
}

void TableWidget::addColumnToPickerWidgets(QString heading)
{
    QTreeWidgetItem* item = new QTreeWidgetItem({heading});
    ui->treeWidget_cols_y->addTopLevelItem(item);

    QCheckBox* cbx = new QCheckBox();
    ui->treeWidget_cols_y->setItemWidget(item, 1, cbx);
    connect(cbx, &QCheckBox::toggled, this, [=](bool checked) {
        onXColCheckBoxToggled(cbx, checked);
    });
    xColCheckBoxes.append(cbx);

    QCheckBox* cby = new QCheckBox();
    ui->treeWidget_cols_y->setItemWidget(item, 2, cby);
    connect(cby, &QCheckBox::toggled, this, [=](bool checked) {
        onYColCheckBoxToggled(cby, checked);
    });

    yColCheckBoxes.append(cby);
}

void TableWidget::onXColCheckBoxToggled(QCheckBox* checkBox, bool checked)
{
    if (checked) {
        // Ensure all other checkboxes are unchecked
        for (int i = 0; i < xColCheckBoxes.count(); i++) {
            QCheckBox* cb = xColCheckBoxes.value(i);
            cb->setChecked(cb == checkBox);
        }
    }

    updateButtonsEnabled();
}

void TableWidget::onYColCheckBoxToggled(QCheckBox* /*checkBox*/, bool /*checked*/)
{
    updateButtonsEnabled();
}

void TableWidget::updateButtonsEnabled()
{
    bool anyXChecked = false;
    foreach (QCheckBox* cb, xColCheckBoxes) {
        if (cb->isChecked()) {
            anyXChecked = true;
            break;
        }
    }
    bool anyYChecked = false;
    foreach (QCheckBox* cb, yColCheckBoxes) {
        if (cb->isChecked()) {
            anyYChecked = true;
            break;
        }
    }

    ui->toolButton_newPlot->setEnabled(anyXChecked && anyYChecked);
    ui->pushButton_addToPlot->setEnabled(anyXChecked && anyYChecked
                                         && mAddToPlotButtonEnabled);

    ui->toolButton_check_all_selected_ycols->setEnabled(
                ui->treeWidget_cols_y->selectedItems().count() > 1);
}

void TableWidget::setRange(RangePtr range)
{
    ui->lineEdit_range->setText(range->toRangeString());
}

void TableWidget::emitPlot(bool newPlot, bool stacked)
{
    ColSelection selection = getColumnsSelection();

    if (selection.xcols.isEmpty()) { return; }
    if (selection.ycols.isEmpty()) { return; }

    Range range = getRange();
    if (range.size() == 0) { return; }

    int ixcol = selection.xcols.value(0);

    QMap<int, ValueFormat> colFormats;
    colFormats.insert(ixcol, mColFormatMap.value(ixcol));
    foreach (int iycol, selection.ycols) {
        colFormats.insert(iycol, mColFormatMap.value(iycol));
    }

    emit plot(newPlot, ixcol, selection.ycols, colFormats, range, stacked);
}

void TableWidget::emitMapPlot(bool newPlot)
{
    ColSelection selection = getColumnsSelection();

    if (selection.xcols.isEmpty()) { return; }
    if (selection.ycols.isEmpty()) { return; }

    Range range = getRange();
    if (range.size() == 0) { return; }

    emit mapPlot(newPlot, selection.xcols.value(0), selection.ycols.value(0), range);
}

void TableWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);

    loadVisibleRows();
}

bool TableWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            if (watched == ui->lineEdit_filterTreeWidgetCols) {
                ui->lineEdit_filterTreeWidgetCols->setText("");
                ui->lineEdit_filterTreeWidgetCols->setFocus();
                return true;
            } else if (watched == ui->treeWidget_cols_y) {
                ui->lineEdit_filterTreeWidgetCols->setText("");
                ui->lineEdit_filterTreeWidgetCols->setFocus();
                return true;
            }
        }
    }

    return QWidget::eventFilter(watched, event);
}

void TableWidget::setupRangeComboBox()
{
    connect(mCsv.data(), &Csv::rangeAdded, this, &TableWidget::onRangeAdded);

    // Special "All" item
    comboBoxAllIndex = ui->comboBox_range->count();
    ui->comboBox_range->addItem("All");

    // Special "Custom" item
    comboBoxCustomIndex = ui->comboBox_range->count();
    ui->comboBox_range->addItem("Custom");

    ui->comboBox_range->setCurrentIndex(comboBoxAllIndex);
}

void TableWidget::updateRangesFromCsv()
{
    allRange = mCsv->allRange();

    // Refresh combo box selection in case the selected range changed
    on_comboBox_range_currentIndexChanged(
                ui->comboBox_range->currentIndex());
}

void TableWidget::addRangeToComboBoxAndMap(RangePtr range)
{
    int index = ui->comboBox_range->count();
    comboBoxRangeMap.insert(index, range);
    ui->comboBox_range->addItem(range->name);
}

Range TableWidget::getRange()
{
    int index = ui->comboBox_range->currentIndex();

    if (index == comboBoxAllIndex) {
        return allRange;
    } else if (index == comboBoxCustomIndex) {
        Range range;
        range.fromRangeString(ui->lineEdit_range->text());
        range.name = ui->lineEdit_range->text();
        return range;
    } else {
        return *(comboBoxRangeMap.value(index).data());
    }
}

void TableWidget::setupDeriveColumnDialog()
{
    connect(&mDeriveColumnDialog, &DeriveColumnDialog::addedNewColumn,
            this, &TableWidget::onNewColumnAdded);
}

void TableWidget::onNewColumnAdded(int index)
{
    if (!mCsv) { return; }
    MatrixPtr mat = mCsv->matrix;

    addColumnToPickerWidgets(mat->heading(index));
    updateTableWidgetFromCsv();
    loadVisibleRows();
    updateRangesFromCsv();
}

void TableWidget::on_toolButton_errors_value_prev_clicked()
{
    showNextError(ValueError, false);
}

void TableWidget::on_toolButton_errors_value_next_clicked()
{
    showNextError(ValueError, true);
}

void TableWidget::on_toolButton_errors_insufCols_prev_clicked()
{
    showNextError(InsufCols, false);
}

void TableWidget::on_toolButton_errors_insufCols_next_clicked()
{
    showNextError(InsufCols, true);
}

void TableWidget::on_toolButton_errors_excessCols_prev_clicked()
{
    showNextError(ExcessCols, false);
}

void TableWidget::on_toolButton_errors_excessCols_next_clicked()
{
    showNextError(ExcessCols, true);
}

void TableWidget::on_toolButton_errors_total_prev_clicked()
{
    showNextError(All, false);
}

void TableWidget::on_toolButton_errors_total_next_clicked()
{
    showNextError(All, true);
}

void TableWidget::on_pushButton_addToPlot_clicked()
{
    emitPlot(false, false);
}

void TableWidget::on_treeWidget_cols_y_itemSelectionChanged()
{
    updateButtonsEnabled();

    // Select corresponding columns in table widget
    ui->tableWidget->blockSignals(true);

    QList<QTreeWidgetItem*> selectedItems = ui->treeWidget_cols_y->selectedItems();
    ui->tableWidget->clearSelection();
    foreach (QTreeWidgetItem* item, selectedItems) {
        int colIndex = ui->treeWidget_cols_y->indexOfTopLevelItem(item);
        QTableWidgetSelectionRange range(0, colIndex,
                                         ui->tableWidget->rowCount() -1,
                                         colIndex);
        ui->tableWidget->setRangeSelected(range, true);
    }

    ui->tableWidget->blockSignals(false);
}

void TableWidget::on_comboBox_range_currentIndexChanged(int index)
{
    QString text;
    bool changeText = false;

    if (index == comboBoxAllIndex) {
        // Special item "All"
        changeText = true;
        text = allRange.toRangeString();
    } else if (index == comboBoxCustomIndex) {
        // Special item "Custom"
        // Enable range line edit, keeping its previous text to be edited
        changeText = false;
    } else {
        changeText = true;
        RangePtr range = comboBoxRangeMap.value(index);
        if (range) {
            text = range->toRangeString();
        } else {
            text = "Error: No such range in map";
        }
    }

    if (changeText) {
        ui->lineEdit_range->setText(text);
    }
}

void TableWidget::on_lineEdit_range_textEdited(const QString& /*arg1*/)
{
    // When the user edits the range text box, change the combo box to "Custom".
    if (ui->comboBox_range->currentIndex() != comboBoxCustomIndex) {
        ui->comboBox_range->setCurrentIndex(comboBoxCustomIndex);
    }
}

void TableWidget::on_action_New_Plot_triggered()
{
    emitPlot(true, false);
}

void TableWidget::on_action_Logic_Stacked_Plot_triggered()
{
    emitPlot(true, true);
}

void TableWidget::on_action_Map_Plot_triggered()
{
    emitMapPlot(true);
}

void TableWidget::on_pushButton_deriveNewColumn_clicked()
{
    int col = ui->tableWidget->currentColumn();
    if (col == -1) { return; }

    mDeriveColumnDialog.show(mCsv, col);
}

void TableWidget::setupFormatDialog()
{
    connect(&mFormatDialog, &ValueFormatDialog::setFormat,
            this, &TableWidget::onColumnFormatSet);
}

void TableWidget::onColumnFormatSet(int colIndex, ValueFormat format)
{
    mColFormatMap.insert(colIndex, format);
    mColUpdateCount.insert(colIndex, mColUpdateCount.value(colIndex) + 1);

    loadVisibleRows();
}

void TableWidget::on_pushButton_setColumnFormat_clicked()
{
    if (!mCsv) { return; }

    QList<QTableWidgetSelectionRange> ranges = ui->tableWidget->selectedRanges();
    if (ranges.isEmpty()) { return; }

    QTableWidgetSelectionRange range = ranges.first();
    int colIndex = range.leftColumn();

    // For sample values given to the dialog to display, use a limited number
    // of rows from the selection start.
    int firstRow = range.topRow();

    mFormatDialog.show(mCsv->matrix->heading(colIndex), colIndex,
                       mColFormatMap.value(colIndex),
                       mCsv->matrix->dataColumn(colIndex).mid(firstRow, 10));
}

void TableWidget::showEvent(QShowEvent* /*event*/)
{
    if (firstShow) {
        firstShow = false;
        Utils::callLater(this, [=](){
            float w = ui->splitter->width();
            int right = w / 5.0;
            int left = w - right;
            ui->splitter->setSizes({left, right});
        });
    }
}

void TableWidget::on_lineEdit_filterTreeWidgetCols_textChanged(const QString &text)
{
    QString simplifiedText = text.toLower().trimmed().simplified();
    bool showAll = simplifiedText.isEmpty();
    QStringList terms = simplifiedText.split(" ");
    for (int i = 0; i < ui->treeWidget_cols_y->topLevelItemCount(); i++) {
        QTreeWidgetItem* item = ui->treeWidget_cols_y->topLevelItem(i);
        if (showAll) {
            item->setHidden(false);
        } else {
            QString itemText = item->text(0).toLower();
            bool foundAllTerms = true;
            foreach (QString term, terms) {
                if (!itemText.contains(term)) {
                    foundAllTerms = false;
                    break;
                }
            }
            item->setHidden(!foundAllTerms);
        }
    }
}

void TableWidget::on_pushButton_clearYColSelection_clicked()
{
    foreach (QCheckBox* cb, yColCheckBoxes) {
        cb->setChecked(false);
    }
}

void TableWidget::on_toolButton_check_all_selected_ycols_clicked()
{
    QList<QTreeWidgetItem*> selectedItems = ui->treeWidget_cols_y->selectedItems();
    bool allChecked = true;
    QList<int> selectedIndexes;
    // Determine whether all selected rows are checked
    foreach (QTreeWidgetItem* item, selectedItems) {
        int index = ui->treeWidget_cols_y->indexOfTopLevelItem(item);
        selectedIndexes.append(index);
        QCheckBox* cb = yColCheckBoxes.value(index);
        if (cb) {
            if (!cb->isChecked()) {
                allChecked = false;
            }
        }
    }
    // If all are checked, uncheck all. Otherwise, check all.
    foreach (int index, selectedIndexes) {
        QCheckBox* cb = yColCheckBoxes.value(index);
        if (cb) {
            cb->setChecked(!allChecked);
        }
    }
}

void TableWidget::on_tableWidget_itemSelectionChanged()
{
    // Select corresponding column items in columns tree widget
    ui->treeWidget_cols_y->blockSignals(true);

    QList<int> selectedCols = selectedTableWidgetColumns();
    ui->treeWidget_cols_y->clearSelection();
    foreach (int colIndex, selectedCols) {
        QTreeWidgetItem* item = ui->treeWidget_cols_y->topLevelItem(colIndex);
        if (item) {
            item->setSelected(true);
        }
    }

    ui->treeWidget_cols_y->blockSignals(false);
}

