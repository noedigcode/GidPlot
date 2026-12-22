/******************************************************************************
 *
 * This file is part of GidPlot.
 * Copyright (C) 2025 Gideon van der Kolf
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

#ifndef PLOTWINDOW_H
#define PLOTWINDOW_H

#include "MapPlot.h"
#include "MarkerEditDialog.h"
#include "PlotMarkerItem.h"
#include "PlotPropertiesDialog.h"
#include "csv.h"
#include "subplot.h"
#include "utils.h"
#include "valueformat.h"

#include "QCustomPlot/qcustomplot.h"

#include "QGeoView/QGVMap.h"

#include <QMainWindow>


namespace Ui {
class PlotWindow;
}

class PlotWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit PlotWindow(int tag = 0, QWidget *parent = nullptr);
    ~PlotWindow();

    // =========================================================================

    enum Dock {
        DockTop, DockBottom, DockLeft, DockRight, DockFloating, DockTab
    };

    int tag();
    QList<LinkPtr> links();
    QList<SubplotPtr> subplots();
    MapPlotPtr mapPlot();
    QSize plotWidgetSize();
    void plotData(CsvPtr csv, int ixcol, int iycol,
                  QMap<int, ValueFormat> colFormats, Range range, bool stacked);
    void plotData(SubplotPtr subplot, CsvPtr csv, int ixcol, int iycol,
                  QMap<int, ValueFormat> colFormats, Range range, bool stacked);
    void plotMap(CsvPtr csv, int ixcol, int iycol, Range range);
    SubplotPtr addSubplot();
    void setTitle(QString title, bool visible = true);
    void setXLabel(QString xlabel);
    void setYLabel(QString ylabel);

    void syncAxisRanges(int linkGroup, QRectF xyrange);
    void syncDataTip(int linkGroup, int index);

    void setupGuiForNormalPlot();
    void setupGuiForMap();

signals:
    void axisRangesChanged(int linkGroup, QRectF xyrange);
    void dataTipChanged(int linkGroup, int index);
    void requestWindowDock(Dock location);
    void requestWindowResize(int width, int height);
    void titleChanged(QString title);
    void linkSettingsTriggered(LinkPtr link);

private slots:
    void plottableClick(QCPAbstractPlottable *plottable, int dataIndex, QMouseEvent *event);
    void onPlotMouseMove(QMouseEvent* event);
    void onPlotMousePress(QMouseEvent* event);
    void onPlotDoubleClick(QMouseEvent* event);
    void onAxisDoubleClick(QCPAxis *axis, QCPAxis::SelectablePart part, QMouseEvent *event);
    void onPlotItemDoubleClick(QCPAbstractItem *item, QMouseEvent *event);
    void onTitleDoubleClick(QMouseEvent* event);

    void onPlotMouseRelease(QMouseEvent* event);

    void onAxisRangesChanged(PlotPtr plot, int linkGroup, QRectF xyrange);
    void onDataTipChanged(PlotPtr plot, int linkGroup, int index);

    void on_action_Dock_to_Screen_Top_triggered();
    void on_action_Dock_to_Screen_Bottom_triggered();
    void on_action_Dock_to_Screen_Left_triggered();
    void on_action_Dock_to_Screen_Right_triggered();
    void on_action_Undocked_triggered();
    void on_action_Tab_in_Main_Window_triggered();

    void on_action_Resize_Plot_triggered();

private:
    Ui::PlotWindow *ui;
    QGVMap* mMapWidget = nullptr;

    int mTag = 0;
    QFont mPlotFont;
    void setPlotFont(QFont font);

    QString mTitle;
    bool mTitleVisible = true;
    QCPTextElement* mPlotTitle = nullptr;

    QByteArray plotToSvg();

    QString sanitizeFilename(QString filename);
    QString filenameForThisPlot();

    // -------------------------------------------------------------------------
    // Mouse drag zoom
private:
    struct Mouse {
        QPoint lastMovePos;
        Qt::MouseButton button;
        QCPAxisRect* axisRect = nullptr;
        QCPAxis* xAxis = nullptr;
        QCPAxis* yAxis = nullptr;
        QPoint start;
        QCPRange startXrange;
        QCPRange startYrange;
        bool mouseDown = false;
        bool isDragging = false;
    } mouse;

    struct {
        QRectF startRect;
        bool mouseDown = false;
        QCPLegend* legend = nullptr;
    } legendDrag;
    QCPLegend* findLegendInAxisRect(QCPAxisRect* axisRect);
    QCPLegend* findLegendUnderPos(QPoint pos);

    // -------------------------------------------------------------------------

    bool eventFilter(QObject *watched, QEvent *event);
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

    // -------------------------------------------------------------------------
    // Plots

    void initPlot(PlotPtr plot);

    QList<PlotPtr> mAllPlots;

    QList<SubplotPtr> mSubplots;
    void initSubplot(SubplotPtr subplot);
    void storeAndDisableCrosshairsOfAllSubplots();
    void restoreCrosshairsOfAllSubplots();

    MapPlotPtr mMapPlot;

    // -----------------------------------------------------------------------
    // Properties dialog

private:
    PlotPropertiesDialog mPropertiesDialog;
    void setupPropertiesDialog();

    // -------------------------------------------------------------------------

private slots:
    void on_action_Save_as_PDF_triggered();
    void on_action_Copy_PNG_triggered();
    void on_action_Copy_SVG_triggered();
    void on_action_Save_as_PNG_triggered();
    void on_action_Save_as_SVG_triggered();
};

#endif // PLOTWINDOW_H
