#include "PlotPropertiesDialog.h"
#include "ui_PlotPropertiesDialog.h"

PlotPropertiesDialog::PlotPropertiesDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::PlotPropertiesDialog)
{
    ui->setupUi(this);

    setWindowFlag(Qt::WindowStaysOnTopHint, true);

    connectWidgets();
}

PlotPropertiesDialog::~PlotPropertiesDialog()
{
    delete ui;
}

void PlotPropertiesDialog::setPlotProperties(Plot::Properties p)
{
    blockSignals(true);

    ui->groupBox_plotCrosshair->setChecked(p.plotCrosshair);
    ui->toolButton_plotCrosshair_hline->setChecked(p.plotHline);
    ui->toolButton_plotCrosshair_vline->setChecked(p.plotVline);
    ui->toolButton_plotCrosshair_dot->setChecked(p.plotDot);

    ui->comboBox_plotCrosshair_snap->setCurrentIndex((int)p.plotSnapOption);
    ui->comboBox_plotCrosshair_snap->setEnabled(p.plotSnapOptionApplicable);

    ui->groupBox_mouseCrosshair->setChecked(p.mouseCrosshair);
    ui->toolButton_mouseCrosshair_hline->setChecked(p.mouseHline);
    ui->toolButton_mouseCrosshair_vline->setChecked(p.mouseVline);
    ui->toolButton_mouseCrosshair_dot->setChecked(p.mouseDot);

    ui->checkBox_showTitle->setEnabled(p.supportShowTitle);
    ui->checkBox_showXlabel->setEnabled(p.supportXlabel);
    ui->lineEdit_xlabel->setEnabled(p.supportXlabel);
    ui->checkBox_showYlabel->setEnabled(p.supportYlabel);
    ui->lineEdit_ylabel->setEnabled(p.supportYlabel);

    ui->checkBox_showTitle->setChecked(p.showTitle);
    ui->lineEdit_title->setText(p.title);
    ui->checkBox_showXlabel->setChecked(p.showXlabel);
    ui->lineEdit_xlabel->setText(p.xlabel);
    ui->checkBox_showYlabel->setChecked(p.showYlabel);
    ui->lineEdit_ylabel->setText(p.ylabel);
    ui->checkBox_showLegend->setChecked(p.showLegend);

    blockSignals(false);
}

void PlotPropertiesDialog::showProperties(PlotPtr plot)
{
    prepAndShow(plot);
}

void PlotPropertiesDialog::connectWidgets()
{
    QList<QGroupBox*> groupBoxes {
        ui->groupBox_mouseCrosshair,
        ui->groupBox_plotCrosshair,

    };
    foreach (QGroupBox* gb, groupBoxes) {
        connect(gb, &QGroupBox::toggled,
                this, &PlotPropertiesDialog::emitPlotPropertiesChanged);
    }

    QList<QCheckBox*> checkBoxes {
        ui->checkBox_showTitle,
        ui->checkBox_showXlabel,
        ui->checkBox_showYlabel,
        ui->checkBox_showLegend
    };
    foreach (QCheckBox* cb, checkBoxes) {
        connect(cb, &QCheckBox::toggled,
                this, &PlotPropertiesDialog::emitPlotPropertiesChanged);
    }

    QList<QToolButton*> checkToolButtons {
        ui->toolButton_plotCrosshair_dot,
        ui->toolButton_plotCrosshair_hline,
        ui->toolButton_plotCrosshair_vline,
        ui->toolButton_mouseCrosshair_dot,
        ui->toolButton_mouseCrosshair_hline,
        ui->toolButton_mouseCrosshair_vline
    };
    foreach (QToolButton* tb, checkToolButtons) {
        connect(tb, &QToolButton::toggled,
              this, &PlotPropertiesDialog::emitPlotPropertiesChanged);
    }

    QList<QLineEdit*> lineEdits {
        ui->lineEdit_title,
        ui->lineEdit_xlabel,
        ui->lineEdit_ylabel
    };
    foreach (QLineEdit* le, lineEdits) {
        connect(le, &QLineEdit::textEdited,
                this, &PlotPropertiesDialog::emitPlotPropertiesChanged);
    }

    connect(ui->comboBox_plotCrosshair_snap,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PlotPropertiesDialog::emitPlotPropertiesChanged);
}

void PlotPropertiesDialog::emitPlotPropertiesChanged()
{
    emit plotPropertiesChanged(mPlot, getPlotProperties());
}

void PlotPropertiesDialog::setupCurvesTree(PlotPtr plot)
{
    ui->treeWidget_curves->clear();
    mTreeItemGraphMap.clear();

    foreach (GraphPtr graph, plot->graphs()) {
        QTreeWidgetItem* item = new QTreeWidgetItem();

        item->setFlags(item->flags() | Qt::ItemIsEditable);

        setItemColorIcon(item, graph->color());
        item->setText(mCurveTreeColName, graph->name());

        mTreeItemGraphMap.insert(item, graph);
        ui->treeWidget_curves->addTopLevelItem(item);
    }
}

void PlotPropertiesDialog::prepAndShow(PlotPtr plot)
{
    mPlot = plot;
    setPlotProperties(plot->getPlotProperties());
    setupCurvesTree(plot);
    show();
}

void PlotPropertiesDialog::setItemColorIcon(QTreeWidgetItem *item, QColor color)
{
    item->setIcon(mCurveTreeColColor, PlotMenu::createColorIcon(color));
}

Plot::Properties PlotPropertiesDialog::getPlotProperties()
{
    Plot::Properties p;

    p.plotCrosshair = ui->groupBox_plotCrosshair->isChecked();
    p.plotHline = ui->toolButton_plotCrosshair_hline->isChecked();
    p.plotVline = ui->toolButton_plotCrosshair_vline->isChecked();
    p.plotDot = ui->toolButton_plotCrosshair_dot->isChecked();

    p.plotSnapOption = (ClosestOption)ui->comboBox_plotCrosshair_snap->currentIndex();

    p.mouseCrosshair = ui->groupBox_mouseCrosshair->isChecked();
    p.mouseHline = ui->toolButton_mouseCrosshair_hline->isChecked();
    p.mouseVline = ui->toolButton_mouseCrosshair_vline->isChecked();
    p.mouseDot = ui->toolButton_mouseCrosshair_dot->isChecked();

    p.showTitle = ui->checkBox_showTitle->isChecked();
    p.title = ui->lineEdit_title->text();
    p.showXlabel = ui->checkBox_showXlabel->isChecked();
    p.xlabel = ui->lineEdit_xlabel->text();
    p.showYlabel = ui->checkBox_showYlabel->isChecked();
    p.ylabel = ui->lineEdit_ylabel->text();
    p.showLegend = ui->checkBox_showLegend->isChecked();

    return p;
}

void PlotPropertiesDialog::on_treeWidget_curves_itemChanged(
        QTreeWidgetItem *item, int column)
{
    if (column == mCurveTreeColName) {

        // Rename graph
        if (!mPlot) { return; }
        GraphPtr graph = mTreeItemGraphMap.value(item);
        if (!graph) { return; }
        mPlot->renameGraph(graph, item->text(column));

    } else {
        // Ignore renaming of other columns
        item->setText(column, "");
    }
}

void PlotPropertiesDialog::on_treeWidget_curves_itemDoubleClicked(
        QTreeWidgetItem *item, int column)
{
    GraphPtr graph = mTreeItemGraphMap.value(item);
    if (!graph) { return; }

    if (column == mCurveTreeColName) {

        ui->treeWidget_curves->editItem(item, column);
        // itemChanged slot will handle renaming

    } else if (column == mCurveTreeColColor) {

        QColor color = QColorDialog::getColor(graph->color(), this);
        if (color.isValid()) {

            if (mPlot) {
                setItemColorIcon(item, color);
                mPlot->setGraphColor(graph, color);
            }

        }
    }
}

void PlotPropertiesDialog::on_toolButton_curve_remove_clicked()
{
    QTreeWidgetItem* item = ui->treeWidget_curves->currentItem();
    if (!item) { return; }

    GraphPtr graph = mTreeItemGraphMap.value(item);
    if (!graph) { return; }

    mTreeItemGraphMap.remove(item);
    delete item; // Remove item from tree widget

    if (!mPlot) { return; }
    mPlot->removeGraph(graph);
}

