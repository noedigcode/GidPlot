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

#include "subplot.h"

#include "utils.h"


Subplot::Subplot(QCPAxisRect *axisRect, QWidget *parentWidget)
    : Plot{parentWidget}, axisRect(axisRect)
{
    mPlot = axisRect->parentPlot();

    xAxis = axisRect->axis(QCPAxis::atBottom);
    connect(xAxis, QOverload<const QCPRange &>::of(&QCPAxis::rangeChanged),
            this, &Subplot::onAxisRangesChanged);

    yAxis = axisRect->axis(QCPAxis::atLeft);
    connect(yAxis, QOverload<const QCPRange &>::of(&QCPAxis::rangeChanged),
            this, &Subplot::onAxisRangesChanged);

    // Default zoom: vertical + horizontal
    axisRect->setRangeZoom(Qt::Vertical | Qt::Horizontal);

    // Make legend items selectable
    mPlot->setInteraction(QCP::iSelectLegend, true);

    // We will manually add plottables to legends per subplot
    mPlot->setAutoAddPlottableToLegend(false);

    if (axisRect->insetLayout()->elements(false).contains(mPlot->legend)) {
        // Use already existing default plot legend for this subplot (axisrect)
        legend = mPlot->legend;
    } else {
        // Create new legend for this subplot (axisrect)
        legend = new QCPLegend();
        legend->setVisible(false);
        axisRect->insetLayout()->addElement(legend, Qt::AlignRight|Qt::AlignTop);
        axisRect->insetLayout()->setMargins(QMargins(12, 12, 12, 12));
        legend->setLayer("legend");
    }
    // Only legend items selectable, not entire legend
    legend->setSelectableParts(QCPLegend::spItems);

    connect(mPlot, &QCustomPlot::mouseMove, this, &Subplot::onPlotMouseMove);
    connect(mPlot, &QCustomPlot::mousePress, this, &Subplot::onPlotMousePress);
    connect(mPlot, &QCustomPlot::mouseRelease, this, &Subplot::onPlotMouseRelease);
    connect(mPlot, &QCustomPlot::axisDoubleClick, this, &Subplot::onAxisDoubleClick);
    connect(mPlot, &QCustomPlot::itemDoubleClick, this, &Subplot::onPlotItemDoubleClick);
    connect(mPlot, &QCustomPlot::selectionChangedByUser,
            this, &Subplot::onPlotSelectionChangedByUser);

    setupCrosshairs();
    setupMenus();
    setupLink();
    setupMarkerEditDialog();
}

SubplotPtr Subplot::newAtBottomOfPlot(QCustomPlot *plot, QWidget *parentWidget)
{
    QCPAxisRect* ar = new QCPAxisRect(plot);
    plot->plotLayout()->addElement(plot->plotLayout()->rowCount(), 0, ar);
    SubplotPtr subplot(new Subplot(ar, parentWidget));
    return subplot;
}

SubplotPtr Subplot::castFromPlot(PlotPtr plot)
{
    return qSharedPointerCast<Subplot>(plot);
}

void Subplot::setupLink()
{
    link->supportPosZoom = true;
}

QCPLegend *Subplot::findLegend(QCPAxisRect *axisRect)
{
    if (!axisRect) { return nullptr; }

    QCPLegend* legend = nullptr;
    for (int i = 0; i < axisRect->insetLayout()->elementCount(); ++i) {
        legend = qobject_cast<QCPLegend*>(axisRect->insetLayout()->elementAt(i));
        if (legend) {
            break;
        }
    }

    return legend;
}

bool Subplot::inAxisRect(QPoint pos)
{
    return (axisRect && (axisRect->selectTest(pos, false) >= 0));
}

void Subplot::onPlotMousePress(QMouseEvent *event)
{
    if (!inAxisRect(event->pos())) { return; }

    mouse.mouseDown = true;
    mouse.button = event->button();
    mouse.start = event->pos();
    mouse.startRelativeToAxisRect = event->pos() - axisRect->topLeft();
    mouse.startXrange = xAxis->range();
    mouse.startYrange = yAxis->range();

    legendMouse.mouseDown = false;
    markerMouse.mouseDown = false;

    // Call markerMouseDown irrelevant of whether we are going to store
    // its pressed for a possible drag action.
    bool markerPressed = markerMouseDown(event);

    if (event->button() == Qt::LeftButton) {
        if (legend && legend->visible() && posIsOnLegend(event->pos())) {
            legendMouse.mouseDown = true;
            mPlot->setInteraction(QCP::iRangeDrag, false); // Disable plot panning
            legendMouse.startRect = axisRect->insetLayout()->insetRect(0);
        } else if (markerPressed) {
            markerMouse.mouseDown = true;
            mPlot->setInteraction(QCP::iRangeDrag, false); // Disable plot panning
        }
    }
}

void Subplot::onPlotItemDoubleClick(QCPAbstractItem *item, QMouseEvent* event)
{
    if (!inAxisRect(event->pos())) { return; }

    foreach (MarkerPtr marker, mMarkers) {
        if (marker->textItem == item) {
            editMarkerText(marker);
            break;
        }
    }
}

void Subplot::onLegendItemRightClicked(QCPPlottableLegendItem *legendItem,
                                       const QPoint &pos)
{
    QCPAbstractPlottable* plottable = legendItem->plottable();
    GraphPtr graph = plottableGraphMap.value(plottable);
    if (!graph) { return; }

    legendMenu.show(pos, graph);
}

void Subplot::onLegendRightClicked(QCPLegend* /*legend*/, const QPoint& pos)
{
    legendMenu.show(pos);
}

void Subplot::onPlotSelectionChangedByUser()
{
    for (GraphPtr graph : mGraphs) {
        QCPPlottableLegendItem *item = legend->itemWithPlottable(graph->plottable());
        if (!item) { continue; }
        if (item->selected() || graph->plottable()->selected()) {

            // Select both
            item->setSelected(true);
            if (graph->graph) {
                graph->graph->setSelection(QCPDataSelection(graph->graph->data()->dataRange()));
            } else if (graph->curve) {
                graph->curve->setSelection(QCPDataSelection(graph->curve->data()->dataRange()));
            }

            setDataTipGraph(graph);
        }
    }
}

void Subplot::plot(CsvPtr csv, int ixcol, int iycol,
                   QMap<int, ValueFormat> colFormats, Range range, bool stack)
{
    if (ixcol >= csv->matrix->colCount()) { return; }
    if (iycol >= csv->matrix->colCount()) { return; }

    bool firstPlot = (axisRect->plottables().size() == 0);

    // Stack setting is only changed for first plot.
    if (firstPlot) {
        mStacked = stack;
    }
    stack = mStacked; // Adhere to stacked setting, whether it was set just now
                      // or by a previous (first) plot.

    const QVector<double> x = csv->matrix->dataColumn(ixcol).mid(range.start, range.size());
    QVector<double> y = csv->matrix->dataColumn(iycol).mid(range.start, range.size());

    Matrix::VectorStats xstats = Matrix::vectorStats(x);
    Matrix::VectorStats ystats = Matrix::vectorStats(y);

    double offset = 0;
    double originalYmax = ystats.max;
    double originalYmin = ystats.min;

    if (stack) {

        // If the data only has one constant value, artificially extend the
        // bounds to 1 or 0 so the curve will be more clear visually once plotted.
        if (ystats.max == ystats.min) {
            if (ystats.min == 0) {
                ystats.max = 1.0;
            } else {
                ystats.min = 0;
            }
        }
        originalYmax = ystats.max;
        originalYmin = ystats.min;

        // Normalize to 0-1 and offset
        offset = graphStackOffset(mGraphs.length());
        for (double& value : y) {
            value = (value - ystats.min) / (ystats.max - ystats.min) + offset;
        }
        ystats.max = 1.0 + offset;
        ystats.min = 0.0 + offset;
    }

    QPen pen = Graph::nextPen(mPenIndex++);

    QString name = csv->matrix->heading(iycol);
    // If range is not all, show range name. Except if stacked, as it takes up
    // too much space.
    if (!range.sameAs(csv->allRange()) && !stack) {
        name = QString("%1 (%2)").arg(name).arg(range.name);
    }

    GraphPtr graph;
    if (xstats.monotonicallyIncreasing) {
        // Graph is more efficient but can only be used if x is monotonically
        // increasing
        QCPGraph* qcpgraph = mPlot->addGraph(xAxis, yAxis);
        graph.reset(new Graph(qcpgraph));
        qcpgraph->setData(x, y);
        qcpgraph->setPen(pen);
        qcpgraph->setName(name);
        mPlotCrosshairSnap = ClosestXOnly;
        mPlotCrosshair->showHorizontalLine = false;
        queueReplot();
    } else {
        // Curve is used otherwise
        QCPCurve* qcpcurve = new QCPCurve(xAxis, yAxis);
        graph.reset(new Graph(qcpcurve));
        qcpcurve->setData(x, y);
        qcpcurve->setPen(pen);
        qcpcurve->setName(name);
        mPlotCrosshairSnap = ClosestXY;
        setEqualAxesButDontReplot(true);
    }
    setGraphColorNoUpdate(graph, pen.color());
    graph->csv = csv;
    graph->range = range;
    graph->xFormatter.setFormat(colFormats.value(ixcol));
    graph->yFormatter.setFormat(colFormats.value(iycol));
    graph->xstats = xstats;
    graph->ystats = ystats;
    mGraphs.append(graph);
    plottableGraphMap.insert(graph->plottable(), graph);
    graph->normalized = stack;
    graph->yoffset = offset;
    graph->originalYmax = originalYmax;
    graph->originalYmin = originalYmin;

    // Record min/max for all graphs
    expandBounds(graph->dataBounds());

    graph->grid.bounds = graph->dataBounds();
    for (int i = 0; i < x.count(); i++) {
        graph->grid.insert(QPointF(x[i], y[i]), i);
    }

    // Set up y-axis format and ticker if this is the first or only graph
    if (mGraphs.count() == 1) {
        if (colFormats.contains(iycol)) {
            yAxisFormatter.setFormat(colFormats.value(iycol));
        }
        // If stacked, y-axis uses text ticks for each graph.
        // Othewise, it uses a ticker corresponding to the format.
        if (stack) {
            if (!mYaxisStackedTicker) {
                // Y axis ticker has not been created yet. Create it now.
                mYaxisStackedTicker.reset(new QCPAxisTickerText);
                yAxis->setTicker(mYaxisStackedTicker);
                yAxis->setSubTicks(false);
            }
        } else {
            if (mYaxisStackedTicker) {
                // Not stacking. Remove previous y axis ticker.
                mYaxisStackedTicker.reset();
            }
            yAxis->setTicker(axisTickerFromFormat(yAxisFormatter.format()));
            xAxis->setNumberFormat(QChar(yAxisFormatter.format().qstringFormatChar()));
            xAxis->setNumberPrecision(yAxisFormatter.format().qstringAccuracyValue());
        }
    }
    // Add new graph to ticker if stacked
    if (stack && mYaxisStackedTicker) {
        addGraphYaxisTicker(graph, name);
    }

    // Set axis tickers according to format if this is the first or only graph.
    if (mGraphs.count() == 1) {
        if (colFormats.contains(ixcol)) {
            xAxisFormatter.setFormat(colFormats.value(ixcol));
            xAxis->setTicker(axisTickerFromFormat(xAxisFormatter.format()));
            xAxis->setNumberFormat(QChar(xAxisFormatter.format().qstringFormatChar()));
            xAxis->setNumberPrecision(xAxisFormatter.format().qstringAccuracyValue());
        }
    }

    legend->addItem(new QCPPlottableLegendItem(legend, graph->plottable()));

    if (mGraphs.count() == 1) {
        setDataTipGraph(mGraphs.value(0));
    }

    // Legend visibility
    updateLegendVisibilityBasedOnAutoEtc();

    if (firstPlot) {
        // Only show all on first plot as to not mess up view when adding more
        // to existing plot.

        // Queue show all to give subplot a chance to be set up and displayed.
        QMetaObject::invokeMethod(this, [=]() { showAll(); }, Qt::QueuedConnection);

    } else {
        queueReplot();
    }
}

void Subplot::setXLabel(QString xlabel, bool visible)
{
    mXlabel = xlabel;
    mXlabelVisible = visible;
    xAxis->setLabel(visible ? xlabel : "");
    mPlot->replot();
}

void Subplot::setYLabel(QString ylabel, bool visible)
{
    mYlabel = ylabel;
    mYlabelVisible = visible;
    yAxis->setLabel(visible ? ylabel : "");
    mPlot->replot();
}

void Subplot::setPlotProperties(Properties p)
{
    // Crosshairs

    if (p.plotCrosshair != mPlotCrosshairVisible) {
        mPlotCrosshairVisibilityChangedByUser = true;
        setPlotCrosshairVisible(p.plotCrosshair);

    }
    mPlotCrosshair->showHorizontalLine = p.plotHline;
    mPlotCrosshair->showVerticalLine = p.plotVline;
    mPlotCrosshair->showCircle = p.plotDot;

    mPlotCrosshairSnap = p.plotSnapOption;

    mMouseCrosshair->setVisible(p.mouseCrosshair);
    mMouseCrosshair->showHorizontalLine = p.mouseHline;
    mMouseCrosshair->showVerticalLine = p.mouseVline;
    mMouseCrosshair->showCircle = p.mouseDot;

    queueReplot();

    // Other properties

    this->setTitle(p.title, p.showTitle);
    setXLabel(p.xlabel, p.showXlabel);
    setYLabel(p.ylabel, p.showYlabel);

    if (p.showLegend != mShowLegend) {
        // Disable legend auto-show if user changes setting
        mAutoShowLegend = false;
        mShowLegend = p.showLegend;
        legend->setVisible(mShowLegend && !mGraphs.isEmpty());
    }
}

void Subplot::renameGraph(GraphPtr graph, QString name)
{
    graph->plottable()->setName(name);

    // Update y-axis tickers if applicable
    renameGraphYaxisTicker(graph, name);

    mPlot->replot();
    updateLegendPlacement();
}

void Subplot::setGraphColor(GraphPtr graph, QColor color)
{
    setGraphColorNoUpdate(graph, color);
    mPlot->replot();
    updateLegendPlacement();
}

void Subplot::removeGraph(GraphPtr graph)
{
    if (!graph) { return; }

    // Remove from legend
    QCPPlottableLegendItem* legendItem = legend->itemWithPlottable(graph->plottable());
    if (legendItem) {
        legend->removeItem(legendItem);
    }

    // Remove from plot
    mPlot->removePlottable(graph->plottable());

    // Remove from data structures
    mGraphs.removeAll(graph);
    plottableGraphMap.remove(graph->plottable());

    // Remove from datatip
    if (dataTipGraph == graph) {
        setDataTipGraph(mGraphs.value(0));
    }

    // Remove y-axis ticker if stacked
    if (mStacked) {
        if (mGraphYaxisTickerPosMap.contains(graph)) {
            if (mYaxisStackedTicker) {
                mYaxisStackedTicker->ticks().remove(mGraphYaxisTickerPosMap.value(graph));
            }
            mGraphYaxisTickerPosMap.remove(graph);
        }
    }

    // Relocate other graphs if stacked
    if (mStacked) {
        restackGraphs();
    }

    // Recalculate overall min/max for remaining graphs
    bounds = QRectF();
    foreach (GraphPtr graph, mGraphs) {
        expandBounds(graph->dataBounds());
    }

    mPlot->replot();

    updateLegendVisibilityBasedOnAutoEtc();
}

Plot::Properties Subplot::getPlotProperties()
{
    Properties p;

    // Crosshairs

    p.plotCrosshair = plotCrosshairVisible();
    p.plotHline = mPlotCrosshair->showHorizontalLine;
    p.plotVline = mPlotCrosshair->showVerticalLine;
    p.plotDot = mPlotCrosshair->showCircle;

    p.plotSnapOption = mPlotCrosshairSnap;
    p.plotSnapOptionApplicable = true;

    p.mouseCrosshair = mMouseCrosshair->visible();
    p.mouseHline = mMouseCrosshair->showHorizontalLine;
    p.mouseVline = mMouseCrosshair->showVerticalLine;
    p.mouseDot = mMouseCrosshair->showCircle;

    // Other properties

    p.title = this->title();
    p.showTitle = this->mTitleVisible;
    p.showLegend = mShowLegend;
    p.xlabel = mXlabel;
    p.showXlabel = mXlabelVisible;
    p.ylabel = mYlabel;
    p.showYlabel = mYlabelVisible;

    return p;
}

void Subplot::queueReplot()
{
    mPlot->replot(QCustomPlot::rpQueuedReplot);
}

QSharedPointer<QCPAxisTicker> Subplot::axisTickerFromFormat(ValueFormat format)
{
    QSharedPointer<QCPAxisTicker> ret;

    switch (format.format) {
    case ValueFormat::PlainValueSignificantDigits:
    case ValueFormat::PlainValueFixedAccuracy:
    case ValueFormat::PlainValueShortestDouble:

        ret.reset(new QCPAxisTicker());

        break;
    case ValueFormat::DateTime: {

        GidQCPAxisTickerDateTime* dateTimeTicker = new GidQCPAxisTickerDateTime();
        dateTimeTicker->setDateTimeSpec(Qt::UTC);
        dateTimeTicker->setDateTimeFormat(format.formatString);
        dateTimeTicker->valueInMs = format.valueInMs;

        ret.reset(dateTimeTicker);

    } break;
    case ValueFormat::TimeRelative: {

        GidQCPAxisTickerTime* timeTicker = new GidQCPAxisTickerTime();
        timeTicker->setTimeFormat(format.formatString);
        timeTicker->valueInMs = format.valueInMs;

        ret.reset(timeTicker);

    } break;
    default:

        ret.reset(new QCPAxisTicker());
        break;
    }

    return ret;
}

void Subplot::syncAxisRanges(QRectF xyrange)
{
    mRangesSyncedFromOutside = true;

    QRectF r(xAxis->range().lower, yAxis->range().lower,
             xAxis->range().size(), yAxis->range().size());
    QPointF center = r.center();
    if (link->linkXpos) {
        center.setX(xyrange.center().x());
    }
    if (link->linkYpos) {
        center.setY(xyrange.center().y());
    }
    if (link->linkXzoom) {
        r.setWidth(xyrange.width());
    }
    if (link->linkYzoom) {
        r.setHeight(xyrange.height());
    }
    r.moveCenter(center);

    xAxis->setRange(r.left(), r.right());
    yAxis->setRange(r.top(), r.bottom());

    queueReplot();
}

void Subplot::syncDataTip(int index)
{
    if (!plotCrosshairVisible()) { return; }
    if (!dataTipGraph) { return; }

    index -= dataTipGraph->range.start;
    double x = dataTipGraph->datax(index);
    double y = dataTipGraph->datay(index);
    mPlotCrosshair->position->setCoords(x, y);
    mPlotCrosshair->text = QString("%1, %2 [%3]")
            .arg(dataTipGraph->xFormatter.formatted(x))
            .arg(dataTipGraph->yFormatter.formatted(y))
            .arg(index);
    queueReplot();
}

void Subplot::resized()
{
    if (mEqualAxes) {
        setEqualAxesAndReplot(true);
    }
    updateLegendPlacement();
}

void Subplot::showEvent()
{
    updateLegendPlacement();
}

void Subplot::keyEvent(QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {

        QKeyEvent* keyEvent = (QKeyEvent*)event;
        switch (keyEvent->key()) {
        case Qt::Key_Shift:
            if (!mEqualAxes) {
                // Holding shift: horizontal zoom
                axisRect->setRangeZoom(Qt::Horizontal);
            }
            break;
        case Qt::Key_Control:
            // Holding control: vertical zoom
            axisRect->setRangeZoom(Qt::Vertical );
            break;
        }

    } else if (event->type() == QEvent::KeyRelease) {

        QKeyEvent* keyEvent = (QKeyEvent*)event;
        switch (keyEvent->key()) {
        case Qt::Key_Shift:
            // Intentional fall-through
        case Qt::Key_Control:
            // Releasing: back to default zoom
            if (!mEqualAxes) {
                axisRect->setRangeZoom(Qt::Vertical | Qt::Horizontal);
            }
            break;

        }
    }
}

double Subplot::graphStackOffset(int index)
{
    // Stacked graphs are normalized to 0-1.0 and then offset.
    // Return index * (1 + offset fraction)
    return -(index * 1.3);
}

void Subplot::restackGraphs()
{
    for (int igraph = 0; igraph < mGraphs.length(); igraph++) {
        GraphPtr graph = mGraphs.at(igraph);
        double newYoffset = graphStackOffset(igraph);
        double oldYoffset = graph->yoffset;
        if (oldYoffset != newYoffset) {

            graph->yoffset = newYoffset;
            graph->ystats.max += newYoffset - oldYoffset;
            graph->ystats.min += newYoffset - oldYoffset;
            // Reset search grid
            graph->grid.map.clear();
            graph->grid.bounds = graph->dataBounds();

            if (graph->graph) {
                QSharedPointer<QCPGraphDataContainer> d = graph->graph->data();
                for (auto it = d->begin(); it != d->end(); ++it) {
                    // Update y value
                    it->value = it->value - oldYoffset + newYoffset;
                    // Add modified values to graph search grid
                    const int index = int(it - d->begin());
                    graph->grid.insert(QPointF(it->key, it->value), index);
                }
            } else if (graph->curve) {
                QSharedPointer<QCPCurveDataContainer> d = graph->curve->data();
                for (auto it = d->begin(); it != d->end(); ++it) {
                    // Update y value
                    it->value = it->value - oldYoffset + newYoffset;
                    // Add modified values to graph search grid
                    const int index = int(it - d->begin());
                    graph->grid.insert(QPointF(it->key, it->value), index);
                }
            }

            updateGraphYaxisTickerPos(graph);
        }
    }
    queueReplot();
}

void Subplot::updateGraphYaxisTickerPos(GraphPtr graph)
{
    // Remove existing and get name
    if (!mGraphYaxisTickerPosMap.contains(graph)) { return; }
    if (!mYaxisStackedTicker) { return; }

    double tickerPos = mGraphYaxisTickerPosMap.value(graph);
    QString name;
    if (mYaxisStackedTicker->ticks().contains(tickerPos)) {
        name = mYaxisStackedTicker->ticks().take(tickerPos);
    }

    addGraphYaxisTicker(graph, name);
}

void Subplot::addGraphYaxisTicker(GraphPtr graph, QString name)
{
    double tickerPos = (graph->ystats.max - graph->ystats.min) / 2
            + graph->ystats.min;

    mYaxisStackedTicker->addTick(tickerPos, name);
    mGraphYaxisTickerPosMap.insert(graph, tickerPos);
}

void Subplot::renameGraphYaxisTicker(GraphPtr graph, QString name)
{
    if (!mYaxisStackedTicker) { return; }
    if (!mGraphYaxisTickerPosMap.contains(graph)) { return; }

    mYaxisStackedTicker->ticks()[mGraphYaxisTickerPosMap.value(graph)] = name;
}

bool Subplot::plotCrosshairVisible()
{
    return mPlotCrosshairVisible;
}

void Subplot::setPlotCrosshairVisible(bool visible)
{
    mPlotCrosshairVisible = visible;

    mPlotCrosshair->setVisible(mPlotCrosshairVisible && !dataTipGraph.isNull());
    queueReplot();
}

bool Subplot::mouseCrosshairVisible()
{
    return mMouseCrosshair->visible();
}

void Subplot::setMouseCrosshairVisible(bool visible)
{
    mMouseCrosshair->setVisible(visible);
    queueReplot();
}

void Subplot::showAll()
{
    // If the plot is a constant horizontal Y line, adjust y axis to display it better.
    if (bounds.height() == 0) {
        if (bounds.top() == 0) {
            // Y = constant zero. Make y axis 1- to 1.
            bounds.setTop(1);
            bounds.setBottom(-1);
        } else if (bounds.top() > 0) {
            // Y = positive constant. Make y axis 0 to y.
            bounds.setBottom(0);
        } else {
            // Y = negative constant. Make y axis y to 0.
            bounds.setTop(0);
        }
    }

    // Calculate a padding so lines at the edges of the axis ranges can be seen,
    // e.g. line on x axis (y = 0), or initial line on y axis (x = 0).
    double paddingPx = 2;
    double ypad = bounds.height() / axisRect->height() * paddingPx;
    double xpad = bounds.width() / axisRect->width() * paddingPx;

    bounds.setLeft(bounds.left() - xpad);
    bounds.setRight(bounds.right() + xpad);
    bounds.setTop(bounds.top() - ypad);
    bounds.setBottom(bounds.bottom() + ypad);

    if (mEqualAxes) {
        updatePlotForEqualAxes(bounds);
    } else {
        xAxis->setRange(bounds.left(), bounds.right());
        yAxis->setRange(bounds.top(), bounds.bottom());
        queueReplot();
    }
}

void Subplot::setEqualAxesButDontReplot(bool fixed)
{
    mEqualAxes = fixed;
    plotMenu.actionEqualAxes->setChecked(fixed);

    if (fixed) {
        axisRect->setRangeZoom(Qt::Vertical | Qt::Horizontal);
    } else {
        axisRect->setRangeZoom(Qt::Horizontal);
    }
}

void Subplot::setEqualAxesAndReplot(bool fixed)
{
    setEqualAxesButDontReplot(fixed);

    if (fixed) {
        QRectF r(xAxis->range().lower, yAxis->range().lower,
                 xAxis->range().size(), yAxis->range().size());
        updatePlotForEqualAxes(r);
    }
}

void Subplot::updatePlotForEqualAxes(QRectF xyrange)
{
    int widthpx = axisRect->width();
    int heightpx = axisRect->height();

    double viewRatio = (double)widthpx / (double)heightpx;
    double rangeRatio = xyrange.width() / xyrange.height();
    QPointF center = xyrange.center();

    if (rangeRatio > viewRatio) {
        /*
         *   view area (axisRect)
         *   ________________
         *  |                |
         *  |................|
         *  |:   xyrange    :|
         *  |:..............:|
         *  |                |
         *  |________________|
         *
         * Desired ranges wider than view area
         * Use the full width (x range) and scale the y range
         */
        xyrange.setHeight(xyrange.width() / viewRatio);
    } else {
        /*
         *   view area (axisRect)
         *   ___.........____
         *  |   :       :    |
         *  |   :       :    |
         *  |   :xyrange:    |
         *  |   :       :    |
         *  |   :       :    |
         *  |___:.......:____|
         *
         * Desired ranges narrower than view area
         * Use the full height (y range) and scale the x range
         */
        xyrange.setWidth(xyrange.height() * viewRatio);
    }

    xyrange.moveCenter(center);

    xAxis->setRange(xyrange.left(), xyrange.right());
    yAxis->setRange(xyrange.top(), xyrange.bottom());
    queueReplot();
}

bool Subplot::plotMouseRightDragZoom(QMouseEvent *event)
{
    /* Handles right mouse button drag zoom on plot. Returns true if plot
     * should be updated (replot). */

    if (!mouse.isDragging) { return false; }
    if (mouse.button != Qt::RightButton) { return false; }

    QPointF axisPos = event->pos() - axisRect->topLeft();
    // Mouse movement relative to start
    double px = axisPos.x() - mouse.startRelativeToAxisRect.x();
    double dx = px / (float)axisRect->width();
    double py = axisPos.y() - mouse.startRelativeToAxisRect.y();
    double dy = py / (float)axisRect->height();

    if (mEqualAxes) {
        dy = -dx;
    }

    // Multiply by factor to make movement more sensitive
    dx *= 10.0;
    dy *= 10.0;

    // Calculate zoomed x range size
    double xsize = mouse.startXrange.size();
    if (dx > 0) {
        // Right mouse movement --> zoom in --> smaller axis range
        xsize /= 1.0 + qAbs(dx);
    } else {
        // Left mouse movement --> zoom out --> larger axis range
        xsize *= 1.0 + qAbs(dx);
    }

    // x "center factor" used to keep start point at same position
    double xcf = (mouse.startRelativeToAxisRect.x()) / (float)axisRect->width();
    // Apply x zoom
    xAxis->setRange(
                (mouse.startXrange.lower + mouse.startXrange.size() * xcf) - xsize * xcf,
                (mouse.startXrange.lower + mouse.startXrange.size() * xcf) + xsize * (1 - xcf));

    // Calculate zoomed y range size
    double ysize = mouse.startYrange.size();
    if (dy < 0) {
        // Upward mouse movement --> zoom in --> smaller axis range
        ysize /= 1.0 + qAbs(dy);
    } else {
        // Downward mouse movement --> zoom out --> larger axis range
        ysize *= 1.0 + qAbs(dy);
    }

    // y "center factor" used to keep start point at same position
    double ycf = (axisRect->height() - mouse.startRelativeToAxisRect.y()) / (float)axisRect->height();
    // Apply y zoom
    yAxis->setRange(
                (mouse.startYrange.lower + mouse.startYrange.size() * ycf) - ysize * ycf,
                (mouse.startYrange.lower + mouse.startYrange.size() * ycf) + ysize * (1 - ycf));

    return true;
}

QString Subplot::coordValToString(double value)
{
    return QString::number(value, 'f', 6);
}

int Subplot::decimalsAt(QCPAxis *axis, double pixel)
{
    double perPixel = std::abs(axis->pixelToCoord(pixel + 1) - axis->pixelToCoord(pixel));
    if (perPixel <= 0 || !std::isfinite(perPixel))
        return 2;
    return qBound(0, int(std::ceil(-std::log10(perPixel))), 15);
}

void Subplot::setupMenus()
{

}

void Subplot::onActionCopyCurveCoordinateTriggered()
{
    GraphPtr graph = dataTipGraph;
    if (!graph) { graph = mGraphs.value(0); }
    if (!graph) { return; }

    QPoint pos = mouse.lastMovePos;
    ClosestCoord closest = findClosestCoord(pos, graph, mPlotCrosshairSnap);
    if (!closest.valid) { return; }

    QGuiApplication::clipboard()->setText(QString("%1, %2")
                        .arg(graph->xFormatter.formatted(closest.coord.x()))
                        .arg(graph->yFormatter.formatted(closest.coord.y())));
}

void Subplot::onActionCopyCurveIndexTriggered()
{
    GraphPtr graph = dataTipGraph;
    if (!graph) { graph = mGraphs.value(0); }
    if (!graph) { return; }

    QPoint pos = mouse.lastMovePos;
    ClosestCoord closest = findClosestCoord(pos, graph, mPlotCrosshairSnap);
    if (!closest.valid) { return; }

    QGuiApplication::clipboard()->setText(QString::number(closest.dataIndex));
}

void Subplot::onActionCopyMouseCoordinateTriggered()
{
    QPointF coord = pixelPosToCoord(mouse.lastMovePos);

    QGuiApplication::clipboard()->setText(QString("%1, %2")
                            .arg(xAxisFormatter.formatted(coord.x()))
                            .arg(yAxisFormatter.formatted(coord.y())));
}

void Subplot::onActionPlaceMarkerOnCurveTriggered()
{
    GraphPtr graph = dataTipGraph;
    if (!graph) { graph = mGraphs.value(0); }
    if (!graph) { return; }

    QPoint pos = mouse.lastMovePos;
    ClosestCoord closest = findClosestCoord(pos, graph, mPlotCrosshairSnap);
    if (!closest.valid) { return; }

    QPointF dataCoord = graph->dataCoordFromScreen(closest.coord);
    MarkerPtr marker = addMarker(closest.coord, dataCoord);

    marker->datasetName = graph->name();
    marker->dataIndex = closest.dataIndex;
    marker->text = "X: $x\nY: $y\nIndex: $i";
    marker->xFormatter.setFormat(graph->xFormatter.format());
    marker->yFormatter.setFormat(graph->yFormatter.format());
    updateMarkerText(marker);
    updateMarkerArrow(marker);

    mPlot->replot();
}

void Subplot::onActionPlaceMarkerAtMouseTriggered()
{
    QPointF coord = pixelPosToCoord(mouse.lastMovePos);

    MarkerPtr marker = addMarker(coord, coord);

    marker->text = "X: $x\nY: $y";
    marker->xFormatter.setFormat(xAxisFormatter.format());
    marker->yFormatter.setFormat(yAxisFormatter.format());
    updateMarkerText(marker);
    updateMarkerArrow(marker);

    mPlot->replot();
}

void Subplot::onActionPasteMarkerTriggered()
{
    GraphPtr graph = dataTipGraph;
    if (!graph) { graph = mGraphs.value(0); }
    if (!graph) { return; }

    QPointF screenCoord;
    QPointF dataCoord;
    bool pastedOnGraph = true;
    int index = Plot::copiedMarkerData.dataIndex - dataTipGraph->range.start;
    if ((index >= 0) && (index < dataTipGraph->dataCount())) {
        // Valid index
        screenCoord = dataTipGraph->coord(index);
        dataCoord = dataTipGraph->dataCoordFromScreen(screenCoord);
        pastedOnGraph = true;
    } else {
        // Invalid index. See if it makes sense pasting the marker using coordinates.
        QRectF rect = Plot::bounds;
        double padx = bounds.width() * 0.5;
        double pady = bounds.height() * 0.5;
        rect.adjust(-padx, -pady, padx, pady);
        bool doPaste = true;
        if (!rect.contains(QPointF(Plot::copiedMarkerData.sourceX,
                                   Plot::copiedMarkerData.sourceY))) {
            // Copied marker coordinates are far out of our bounds.
            // Confirm with user.
            int button = QMessageBox::question(nullptr, "Paste Marker",
                QString("Are you sure you want to paste the marker?\n"
                "The copied marker has no data index and it may fall far outside "
                "of this plot's bounds.\n"
                "Source dataset: %1, x: %2, y: %3;\n")
                .arg(Plot::copiedMarkerData.sourceTitle)
                .arg(Plot::copiedMarkerData.sourceXaxis)
                .arg(Plot::copiedMarkerData.sourceYaxis));
            if (button != QMessageBox::Yes) {
                doPaste = false;
            }
        }
        if (doPaste) {
            screenCoord = QPointF(Plot::copiedMarkerData.sourceX,
                                  Plot::copiedMarkerData.sourceY);
            dataCoord = screenCoord;
            pastedOnGraph = false;
        } else {
            return;
        }
    }

    MarkerPtr marker = addMarker(screenCoord, dataCoord);

    marker->datasetName = graph->name();
    marker->dataIndex = Plot::copiedMarkerData.dataIndex;
    marker->text = Plot::copiedMarkerData.text;
    if (pastedOnGraph) {
        marker->xFormatter.setFormat(graph->xFormatter.format());
        marker->yFormatter.setFormat(graph->yFormatter.format());
    } else {
        marker->xFormatter.setFormat(xAxisFormatter.format());
        marker->yFormatter.setFormat(yAxisFormatter.format());
    }
    updateMarkerText(marker);
    updateMarkerArrow(marker);

    mPlot->replot();
}

void Subplot::onActionMeasureTriggered()
{
    if (mCurrentMeasure) {
        // Busy with a measure. This action toggles between starting and ending
        // a measure. End the current one now.
        clearCurrentMeasure();
        return;
    }

    QPoint pos = mouse.lastMovePos;
    QPointF mouseCoord(xAxis->pixelToCoord(pos.x()),
                       yAxis->pixelToCoord(pos.y()));

    MeasurePtr m = MeasurePtr::create();
    m->tag = QString("Measure %1").arg(mMeasureCounter++);

    QList<MarkerPtr> ab;
    for (int i = 0; i < 2; i++) {

        QString text = QString("%1 A\n$x, $y").arg(m->tag);
        MarkerPtr a = newMeasureMarker(mouseCoord, text);

        ab.append(a);
    }

    m->a = ab.value(0);
    m->b = ab.value(1);

    startMeasure(m);
    mPlot->replot();
}

void Subplot::onActionEqualAxesTriggered()
{
    setEqualAxesAndReplot(plotMenu.actionEqualAxes->isChecked());
}

bool Subplot::plotMouseMove(QMouseEvent *event)
{
    bool replot = false;

    if (inAxisRect(event->pos()) && xAxis && yAxis) {

        QPointF mouseCoord(xAxis->pixelToCoord(event->x()),
                           yAxis->pixelToCoord(event->y()));

        if (mCurrentMeasure) {
            mCurrentMeasure->b->plotMarker->position->setCoords(mouseCoord);
            mCurrentMeasure->b->screenCoord = mouseCoord;
            if (dataTipGraph) {
                mCurrentMeasure->b->dataCoord = dataTipGraph->dataCoordFromScreen(
                            mouseCoord);
            } else {
                mCurrentMeasure->b->dataCoord = mouseCoord;
            }
            QPointF delta = mCurrentMeasure->b->dataCoord
                    - mCurrentMeasure->a->dataCoord;
            mCurrentMeasure->b->text = QString("%1 B\n$x, $y\ndx: %2, dy: %3")
                    .arg(mCurrentMeasure->tag)
                    .arg(mMeasureDeltaXFormatter.formatted(delta.x()))
                    .arg(mMeasureDeltaYFormatter.formatted(delta.y()));
            updateMarkerText(mCurrentMeasure->b);
            updateMarkerArrow(mCurrentMeasure->b);

            replot = true;
        }

        // - Only update crosshairs if not dragging as it could slow down dragging
        // - Use event buttons and not recorded mouse down button, as button
        //   could have been pressed down on another subplot and move over
        //   this one.

        if (event->buttons() == Qt::NoButton) {

            replot |= updatePlotCrosshair(event->pos());

            // Update mouse crosshair
            if (mMouseCrosshair->visible()) {
                mMouseCrosshair->position->setCoords(mouseCoord);

                QString x = xAxisFormatter.formatted(mouseCoord.x());
                QString y = yAxisFormatter.formatted(mouseCoord.y());

                if (mStacked) {
                    // If stacked, don't show Y position in mouse crosshair as
                    // it will be wrong due to the offsets of the plots.
                    mMouseCrosshair->text = QString("X: %1").arg(x);
                } else {
                    mMouseCrosshair->text = QString("%1, %2").arg(x).arg(y);
                }
                replot = true;
            }
        }
    }

    return replot;
}

void Subplot::updateLegendVisibilityBasedOnAutoEtc()
{
    // mAutoShowLegend will be on initially before the user has toggled the
    // legend visibility.
    if (mAutoShowLegend) {
        if (mStacked) {
            // Don't automatically show if stacked, as signal names are given in
            // the y-axis.
            mShowLegend = false;
        } else {
            // If auto-show is on, show if there are more than one plots
            mShowLegend = (mGraphs.count() > 1);
        }
    }
    legend->setVisible(mShowLegend && !mGraphs.isEmpty());
    if (legend->visible()) {
        updateLegendPlacement();
    }
}

bool Subplot::posIsOnLegend(QPoint pos)
{
    if (!legend) { return false; }

    return (legend->selectTest(pos, false) >= 0);
}

bool Subplot::legendMouseMove(QMouseEvent *event)
{
    if (!axisRect) { return false; }
    if (!legend) { return false; }
    if (!legend->visible()) { return false; }

    bool replot = false;

    if (legendMouse.mouseDown) {

        QPoint delta = event->pos() - mouse.start;

        QSize legendSize = legend->minimumOuterSizeHint();
        QRect axisRectPixels = axisRect->rect();
        QRect legendRectPixels(
                    legendMouse.startRect.x() * axisRectPixels.width(),
                    legendMouse.startRect.y() * axisRectPixels.height(),
                    legendSize.width(),
                    legendSize.height());
        legendRectPixels.translate(delta);

        int movex = 0;
        // Keep right edge inside plot
        if (legendRectPixels.right() > axisRectPixels.width()) {
            movex = -(legendRectPixels.right() - axisRectPixels.width());
        }
        // Keep left edge inside plot (overrides right)
        if (legendRectPixels.left() < 0) {
            movex = -legendRectPixels.left();
        }
        int movey = 0;
        // Keep bottom edge inside plot
        if (legendRectPixels.bottom() > axisRectPixels.height()) {
            movey = -(legendRectPixels.bottom() - axisRectPixels.height());
        }
        // Keep top edge inside plot (overrides bottom)
        if (legendRectPixels.top() < 0) {
            movey = -legendRectPixels.top();
        }
        legendRectPixels.translate(movex, movey);

        // Normalise
        QRectF legendRectNorm(
                    (double)(legendRectPixels.left()) / axisRectPixels.width(),
                    (double)(legendRectPixels.top()) / axisRectPixels.height(),
                    (double)(legendRectPixels.width()) / axisRectPixels.width(),
                    (double)(legendRectPixels.height()) / axisRectPixels.height());

        // Note that QCustomPlot::axisRect()->insetLayout() insetPlacement must
        // be QCPLayoutInset::ipFree for below to take effect.
        // This is set elsewhere.
        axisRect->insetLayout()->setInsetRect(0, legendRectNorm);

        replot = true;
    }

    return replot;
}

void Subplot::updateLegendPlacement()
{
    if (!mPlot->isVisible()) { return; }

    QRect axisRectPixels = axisRect->rect();
    QSize legendSize = legend->minimumOuterSizeHint();

    QRectF rect = axisRect->insetLayout()->insetRect(0);
    double x = rect.x() * axisRectPixels.width();
    double y = rect.y() * axisRectPixels.height();
    double w = double(legendSize.width());
    double h = double(legendSize.height());

    if (mFirstLegendPlacement) {
        mFirstLegendPlacement = false;
        // Set free layout so legend can be moved freely
        axisRect->insetLayout()->setInsetPlacement(0, QCPLayoutInset::ipFree);
        // Zero margins so legend can be moved to the edges
        axisRect->insetLayout()->setMargins(QMargins(0, 0, 0, 0));
        x = axisRectPixels.width() - legendSize.width() - 10;
        y = 10;
    } else {
        // Ensure the legend is within view
        if ((x + w) > axisRectPixels.width()) {
            x = axisRectPixels.width() - w;
        }
        if (x < 0) { x = 0; }
        if ((y + h) > axisRectPixels.height()) {
            y = axisRectPixels.height() - h;
        }
        if (y < 0) { y = 0; }
    }

    double xNorm = x / axisRectPixels.width();
    double yNorm = y / axisRectPixels.height();
    double wNorm = w / axisRectPixels.width();
    double hNorm = h / axisRectPixels.height();

    rect.setX(xNorm);
    rect.setY(yNorm);
    rect.setWidth(wNorm);
    rect.setHeight(hNorm);
    axisRect->insetLayout()->setInsetRect(0, rect);
    mPlot->replot();
}

void Subplot::onLegendMenuRenameTriggered(GraphPtr graph)
{
    if (!graph) { return; }

    bool ok;
    QString name = QInputDialog::getText(mParentWidget, "Curve Name", "Name",
                                         QLineEdit::Normal,
                                         graph->name(), &ok);
    if (!ok) { return; }
    renameGraph(graph, name);
}

void Subplot::onLegendMenuColorTriggered(GraphPtr graph)
{
    if (!graph) { return; }

    QColor color = QColorDialog::getColor(graph->color(), mParentWidget);
    if (!color.isValid()) { return; }

    setGraphColor(graph, color);
}

void Subplot::onLegendMenuDeleteTriggered(GraphPtr graph)
{
    if (!graph) { return; }
    removeGraph(graph);
}

void Subplot::onLegendMenuHideTriggered()
{
    // Disable legend auto-show as the user specifically hid the legend.
    mAutoShowLegend = false;
    mShowLegend = false;
    legend->setVisible(false);
}

void Subplot::onLegendMenuPropertiesTriggered()
{
    requestShowPlotProperties();
}

void Subplot::setDataTipGraph(GraphPtr graph)
{
    dataTipGraph = graph;
    // Refresh plot crosshair visibility (in case graph is null)
    setPlotCrosshairVisible(mPlotCrosshairVisible);

    // Ensure last mouse position is valid to protect against zero position
    // and very large plot coordinates causing the closest coord calculation
    // to break.
    if (mouse.lastMovePosIsValid) {
        updatePlotCrosshair(mouse.lastMovePos);
        queueReplot();
    }
}

void Subplot::setGraphColorNoUpdate(GraphPtr graph, QColor color)
{
    QCPAbstractPlottable* plottable = graph->plottable();
    QPen pen = plottable->pen();
    pen.setColor(color);
    plottable->setPen(pen);
    plottable->selectionDecorator()->setPen(QPen(color, 2));
}

void Subplot::setupMarkerEditDialog()
{
    mMarkerEditDialog.setNormalPlotMode();
}

Subplot::MarkerPtr Subplot::addMarker(QPointF screenCoord, QPointF dataCoord)
{
    PlotMarkerItem* dot = new PlotMarkerItem(mPlot, axisRect, xAxis, yAxis);
    dot->setLayer("markers");
    dot->position->setCoords(screenCoord);
    dot->circleSize = 10;
    dot->circleFillBrush = QBrush(QColor(255, 0, 0, 100));
    dot->linePen.setStyle(Qt::DashLine);

    QCPItemText* label = new QCPItemText(mPlot);
    label->setClipAxisRect(axisRect);
    label->position->setAxes(xAxis, yAxis);
    label->setFont(mPlot->font());
    label->setLayer("marker-labels");
    label->position->setParentAnchor(dot->anchor);
    // Pixel position is set relative to the anchor assigned above
    label->position->setPixelPosition(label->position->pixelPosition() + QPointF(10, -10));
    label->setPadding(QMargins(2, 2, 2, 2));
    label->setPen(QPen(Qt::black));
    label->setBrush(QBrush(QColor("#f8fabe")));
    label->setPositionAlignment(Qt::AlignLeft | Qt::AlignBottom);

    QCPItemLine* arrow = new QCPItemLine(mPlot);
    arrow->setClipAxisRect(axisRect);
    foreach (QCPItemPosition* position, arrow->positions()) {
        position->setAxes(xAxis, yAxis);
    }
    arrow->setLayer("markers");
    arrow->end->setCoords(screenCoord);
    arrow->setHead(QCPLineEnding::esSpikeArrow);

    MarkerPtr marker(new Marker());
    marker->screenCoord = screenCoord;
    marker->dataCoord = dataCoord;
    marker->plotMarker = dot;
    marker->textItem = label;
    marker->arrow = arrow;
    marker->text = "$x, $y";

    mMarkers.prepend(marker);
    updateMarkerText(marker);
    updateMarkerArrow(marker);

    mPlot->replot();

    return marker;
}

bool Subplot::markerMouseDown(QMouseEvent *mouseEvent)
{
    MarkerPtr marker = findMarkerUnderPos(mouseEvent->pos());
    markerMouse.marker = marker;

    if (marker) {
        // Bring marker to the front (setting layer again puts it a the top)
        marker->plotMarker->setLayer(marker->plotMarker->layer());
        marker->textItem->setLayer(marker->textItem->layer());
        marker->arrow->setLayer(marker->arrow->layer());
        // Move to start of markers list (top to bottom)
        mMarkers.removeAll(marker);
        mMarkers.prepend(marker);
        mPlot->replot();

        markerMouse.startTextPixelPos = marker->textItem->position->pixelPosition();
    }
    return !marker.isNull();
}

bool Subplot::markerMouseMove(QMouseEvent *mouseEvent)
{
    if (!markerMouse.marker) { return false; }

    bool replot = false;

    if (markerMouse.mouseDown) {
        QPoint delta = mouseEvent->pos() - mouse.start;
        markerMouse.marker->textItem->position->setPixelPosition(
                    markerMouse.startTextPixelPos + QPointF(delta));
        updateMarkerArrow(markerMouse.marker);
        replot = true;
    }

    return replot;
}

void Subplot::markerMouseUp()
{
    markerMouse.marker.reset();
    markerMouse.mouseDown = false;
}

Subplot::MarkerPtr Subplot::findMarkerUnderPos(QPoint pos)
{
    MarkerPtr ret;

    // Markers are kept top to bottom in the list, so iterating will catch the
    // top-most one first
    foreach (MarkerPtr marker, mMarkers) {
        if (marker->textItem) {
            double dist = marker->textItem->selectTest(pos, false);
            if ((dist >= 0) && (dist < mPlot->selectionTolerance())) {
                ret = marker;
                break;
            }
        }
    }

    return ret;
}

bool Subplot::markerRightClick(QPoint pos)
{
    MarkerPtr marker = markerMouse.marker;
    if (!marker) { return false; }

    QMenu* menu = new QMenu();
    connect(menu, &QMenu::aboutToHide, this, [=]() { menu->deleteLater(); });

    // Use weak pointer to not capture shared pointer in lambdas that might
    // hold on to it.
    QWeakPointer<Marker> mWptr(markerMouse.marker);

    menu->addAction(QIcon("://edit"), "Edit",
                    this, [this, mWptr]()
    {
        MarkerPtr m(mWptr);
        if (!m) { return; }
        editMarkerText(m);
    });

    menu->addAction(QIcon("://copy"), "Copy Text/Marker",
                    this, [this, mWptr]()
    {
        MarkerPtr m(mWptr);
        if (!m) { return; }

        // Copy text, as displayed, to OS clipboard
        QGuiApplication::clipboard()->setText(m->textItem->text());

        // Store marker data for other plots to use
        Plot::copiedMarkerData.text = m->text;
        Plot::copiedMarkerData.dataIndex = m->dataIndex + dataTipGraph->range.start;
        Plot::copiedMarkerData.valid = true;
        Plot::copiedMarkerData.sourceX = m->dataCoord.x();
        Plot::copiedMarkerData.sourceY = m->dataCoord.y();
        Plot::copiedMarkerData.sourceXaxis = mXlabel;
        Plot::copiedMarkerData.sourceYaxis = mYlabel;
        Plot::copiedMarkerData.sourceTitle = Plot::title();
    });

    menu->addAction(QIcon("://coordinate"), "Copy Coordinate",
                    this, [this, mWptr]()
    {
        MarkerPtr m(mWptr);
        if (!m) { return; }

        // Copy marker coordinate to OS clipboard
        QGuiApplication::clipboard()->setText(
                    QString("%1, %2")
                    .arg(m->xFormatter.formatted(m->dataCoord.x()))
                    .arg(m->yFormatter.formatted(m->dataCoord.y())));
    });

    QAction* measureAction = menu->addAction(QIcon("://measure"),
                                             "Measure From This Marker",
                                             this, [this, mWptr]()
    {
        MarkerPtr a(mWptr);
        if (!a) { return; }

        MeasurePtr meas = MeasurePtr::create();
        meas->tag = QString("Measure %1").arg(mMeasureCounter++);

        QString btext = QString("%1 B\n$lat, $lon").arg(meas->tag);
        MarkerPtr b = newMeasureMarker(a->screenCoord, btext);
        b->xFormatter.setFormat(a->xFormatter.format());
        b->yFormatter.setFormat(a->yFormatter.format());

        meas->a = a;
        meas->b = b;

        startMeasure(meas);
        mPlot->replot();
    });
    measureAction->setEnabled(!mCurrentMeasure);

    menu->addSeparator();

    menu->addAction(QIcon("://delete"), "Delete Marker",
                    this, [this, mWptr]()
    {
        MarkerPtr m(mWptr);
        if (!m) { return; }
        deleteMarker(m);
    });

    menu->popup(mPlot->mapToGlobal(pos));

    return true;
}

void Subplot::updateMarkerArrow(MarkerPtr marker)
{
    QCPItemText* textBox = marker->textItem;

    marker->arrow->end->setCoords(marker->plotMarker->position->coords());

    QPointF point = marker->arrow->end->pixelPosition();
    QRectF rect(textBox->topLeft->pixelPosition(),
                textBox->bottomRight->pixelPosition());

    QCPItemAnchor* anchor = nullptr;
    if (point.x() < rect.left()) {
        if (point.y() > rect.bottom()) {
            anchor = textBox->bottomLeft;
        } else if (point.y() < rect.top()) {
            anchor = textBox->topLeft;
        } else {
            anchor = textBox->left;
        }
    } else if (point.x() > rect.right()) {
        if (point.y() > rect.bottom()) {
            anchor = textBox->bottomRight;
        } else if (point.y() < rect.top()) {
            anchor = textBox->topRight;
        } else {
            anchor = textBox->right;
        }
    } else if (point.y() < rect.top()) {
        anchor = textBox->top;
    } else {
        anchor = textBox->bottom;
    }

    marker->arrow->start->setParentAnchor(anchor);
}

void Subplot::updateMarkerText(MarkerPtr marker)
{
    QString text = marker->text;
    text.replace("$i", QString::number(marker->dataIndex));
    text.replace("$x", marker->xFormatter.formatted(marker->dataCoord.x()));
    text.replace("$y", marker->yFormatter.formatted(marker->dataCoord.y()));
    text.replace("$name", marker->datasetName);
    text.replace("$$", "$");
    marker->textItem->setText(text);
}

void Subplot::editMarkerText(MarkerPtr marker)
{
    if (!marker) { return; }

    mMarkerEditDialog.edit(marker->text,
                           marker->plotMarker->showHorizontalLine,
                           marker->plotMarker->showVerticalLine,
                           marker->plotMarker->showCircle,
                           [this, markerWkPtr = marker.toWeakRef()]()
    {
        MarkerPtr m(markerWkPtr);
        if (!m) { return; }

        m->text = mMarkerEditDialog.text();
        m->plotMarker->showHorizontalLine = mMarkerEditDialog.showHline();
        m->plotMarker->showVerticalLine = mMarkerEditDialog.showVline();
        m->plotMarker->showCircle = mMarkerEditDialog.showDot();

        updateMarkerText(m);
        updateMarkerArrow(m);
        mPlot->replot();
    });
}

void Subplot::deleteMarker(MarkerPtr marker)
{
    if (!marker) { return; }

    mPlot->removeItem(marker->arrow);
    mPlot->removeItem(marker->textItem);
    mPlot->removeItem(marker->plotMarker);
    mMarkers.removeAll(marker);

    // Remove related measure
    foreach (MeasurePtr m, mMeasures) {
        if ((m->a == marker) || (m->b == marker)) {
            mMeasures.removeAll(m);
            if (mCurrentMeasure == m) {
                clearCurrentMeasure();
            }
        }
    }

    mPlot->replot();
}

void Subplot::setMeasureDeltaFormatter(ValueFormatter *formatter,
                                       ValueFormat sourceFormat)
{
    if (sourceFormat.format == ValueFormat::DateTime) {
        // Create a time formatter with similar format from the DateTime formatter
        // for representing the delta time.
        ValueFormat f = ValueFormat::timeRelative(
                    ValueFormat::timeRelativeFromDateTimeFormat(
                        sourceFormat.formatString));
        f.valueInMs = sourceFormat.valueInMs;
        formatter->setFormat(f);
    } else {
        formatter->setFormat(sourceFormat);
    }
}

Subplot::MarkerPtr Subplot::newMeasureMarker(QPointF screenCoord, QString text)
{
    QPointF dataCoord;
    if (dataTipGraph) {
        dataCoord = dataTipGraph->dataCoordFromScreen(screenCoord);
    } else {
        dataCoord = screenCoord;
    }
    MarkerPtr m = addMarker(screenCoord, dataCoord);
    m->text = text;
    if (dataTipGraph) {
        m->xFormatter.setFormat(dataTipGraph->xFormatter.format());
        m->yFormatter.setFormat(dataTipGraph->yFormatter.format());
    } else {
        m->xFormatter.setFormat(xAxisFormatter.format());
        m->yFormatter.setFormat(yAxisFormatter.format());
    }
    updateMarkerText(m);
    updateMarkerArrow(m);
    m->plotMarker->showCircle = false;
    m->plotMarker->showVerticalLine = true;
    m->plotMarker->showHorizontalLine = true;
    return m;
}

void Subplot::startMeasure(MeasurePtr meas)
{
    if (mCurrentMeasure) {
        // Busy with a measure. End it before starting a new one.
        clearCurrentMeasure();
    }

    // Set the measure delta formatters using the start measure as a base, but
    // adapting it if needed to represent delta values.
    setMeasureDeltaFormatter(&mMeasureDeltaXFormatter,
                             meas->a->xFormatter.format());
    setMeasureDeltaFormatter(&mMeasureDeltaYFormatter,
                             meas->a->yFormatter.format());

    Plot::plotMenu.setMeasureActionStarted();

    mMeasures.append(meas);
    mCurrentMeasure = meas;
}

void Subplot::clearCurrentMeasure()
{
    mCurrentMeasure.reset();
    // Restore measure action text that was set to end measure when started
    Plot::plotMenu.setMeasureActionEnded();
}

void Subplot::setupCrosshairs()
{
    mPlotCrosshair = new PlotMarkerItem(mPlot, axisRect, xAxis, yAxis);
    mPlotCrosshair->setClipAxisRect(axisRect);
    mPlotCrosshair->setLayer("crosshairs");
    mPlotCrosshair->circleSize = 7;
    mPlotCrosshair->showVerticalLine = true;

    mMouseCrosshair = new PlotMarkerItem(mPlot, axisRect, xAxis, yAxis);
    mMouseCrosshair->setClipAxisRect(axisRect);
    mMouseCrosshair->setLayer("crosshairs");
    mMouseCrosshair->circleSize = 7;
    mMouseCrosshair->showVerticalLine = true;
    mMouseCrosshair->showHorizontalLine = true;
    mMouseCrosshair->setVisible(false);

    queueReplot();
}

bool Subplot::updatePlotCrosshair(QPoint mousePos)
{
    bool replot = false;

    if (mPlotCrosshairVisible && dataTipGraph) {

        QElapsedTimer timer;
        timer.start();

        ClosestCoord closest = findClosestCoord(mousePos,
                                                dataTipGraph,
                                                mPlotCrosshairSnap);

        // Update the plot crosshair
        // If it takes too long to update, disable the plot crosshair
        // automatically. However, if the user has enabled it, leave
        // it alone.
        if ((timer.elapsed() > 100) && !mPlotCrosshairVisibilityChangedByUser) {
            setPlotCrosshairVisible(false);
        } else if (closest.valid) {
            mPlotCrosshair->position->setCoords(closest.coord);
            mPlotCrosshair->text = QString("%1, %2 [%3]")
                    .arg(dataTipGraph->xFormatter.formatted(closest.coord.x()))
                    .arg(dataTipGraph->yFormatter.formatted(
                             dataTipGraph->dataYFromScreen(closest.coord.y())))
                    .arg(closest.dataIndex);
            emit dataTipChanged(link->group,
                        closest.dataIndex + dataTipGraph->range.start);
            replot = true;

            mPlotCrosshairIndex = closest.dataIndex;
        }
    }

    return replot;
}

QPointF Subplot::pixelPosToCoord(QPoint pos)
{
    return QPointF(xAxis->pixelToCoord(pos.x()),
                   yAxis->pixelToCoord(pos.y()));
}

QPoint Subplot::coordToPixelPos(QPointF coord)
{
    return QPoint(xAxis->coordToPixel(coord.x()),
                  yAxis->coordToPixel(coord.y()));
}

void Subplot::onPlotMouseMove(QMouseEvent *event)
{
    // Note: Do not limit to axisRect as mouse may be outside of window but
    // busy dragging.

    mouse.lastMovePos = event->pos();
    mouse.lastMovePosIsValid = true;

    // Start dragging if we have moved further than threshold
    if (mouse.mouseDown && !mouse.isDragging) {
        double px = event->pos().x() - mouse.start.x();
        double py = event->pos().y() - mouse.start.y();
        if (QPointF(px, py).manhattanLength() > 5.0) {
            mouse.isDragging = true;
        }
    }

    bool replot = false;
    if (legendMouse.mouseDown) {
        replot |= legendMouseMove(event);
    } else if (markerMouse.mouseDown) {
        replot |= markerMouseMove(event);
    } else {
        replot |= plotMouseMove(event);
    }

    replot |= plotMouseRightDragZoom(event);

    if (replot) {
        queueReplot();
    }
}

void Subplot::onPlotMouseRelease(QMouseEvent *event)
{
    mouse.mouseDown = false;

    if (event->button() == Qt::RightButton) {
        if (!mouse.isDragging) {
            // Was not dragging. Trigger mouse right click event
            plotRightClicked(event->pos());
        }
    } else if (event->button() == Qt::LeftButton) {
        if (!mouse.isDragging) {
            // Was not dragging. Trigger mouse click event
            plotLeftClicked(event->pos());
        }
        mPlot->setInteraction(QCP::iRangeDrag, true); // Re-enable plot panning
    }

    legendMouse.mouseDown = false;
    markerMouseUp();
    mouse.mouseDown = false;
    mouse.isDragging = false;
}

void Subplot::plotRightClicked(const QPoint &pos)
{
    if (!inAxisRect(pos)) { return; }

    bool used = false;

    if (legend && legend->visible()) {

        // Check if plottable item in legend has been right clicked
        for (int i = 0; i < legend->itemCount(); i++) {
            QCPAbstractLegendItem* legendItem = legend->item(i);
            if (legendItem && legendItem->selectTest(pos, false) >= 0) {
                QCPPlottableLegendItem* plItem = qobject_cast<QCPPlottableLegendItem*>(legendItem);
                if (plItem) {
                    onLegendItemRightClicked(plItem, pos);
                    used = true;
                }
            }
        }

        if (!used) {
            // Plottable item was not clicked. // Check if legend has been right clicked
            if (posIsOnLegend(pos)) {
                onLegendRightClicked(legend, pos);
                used = true;
            }
        }
    }

    if (!used) {
        used = markerRightClick(pos);
    }

    if (!used) {
        // Plot area
        plotMenu.menu.popup(mPlot->mapToGlobal(pos));
    }
}

void Subplot::plotLeftClicked(const QPoint& /*pos*/)
{
    // Clear current measure whether this click is inside this axisRect or not
    if (mCurrentMeasure) {
        // Stop measuring
        clearCurrentMeasure();
    }
}

void Subplot::onAxisRangesChanged()
{
    // If range change is due to a sync from another linked plot, ignore it as
    // to not create a possible infinite loop.
    if (mRangesSyncedFromOutside) {
        mRangesSyncedFromOutside = false;
        mRangesChanged = false;
        return;
    }

    // React on ranges changed in a function on the event loop.
    // Use below flag in order to only react once when both x and y axis triggered
    // this slot.
    mRangesChanged = true;
    Utils::callLater(this, [=]()
    {
        if (mRangesChanged) {
            mRangesChanged = false;
            QRectF r(xAxis->range().lower, yAxis->range().lower,
                     xAxis->range().size(), yAxis->range().size());
            emit axisRangesChanged(link->group, r);
        }
    });
}

void Subplot::onAxisDoubleClick(QCPAxis *axis, QCPAxis::SelectablePart part,
                                QMouseEvent* /*event*/)
{
    bool ourAxis = (axis == xAxis) || (axis == yAxis);
    if (!ourAxis) { return; }

    if (part == QCPAxis::spAxisLabel) {
        bool ok;
        QString text = QInputDialog::getText(mParentWidget, "Axis Label", "Label",
                                              QLineEdit::Normal,
                                              axis->label(),
                                              &ok);
        if (ok) {
            if (axis == xAxis) {
                setXLabel(text, mXlabelVisible);
            } else if (axis == yAxis) {
                setYLabel(text, mYlabelVisible);
            }
        }
    }
}

Subplot::LegendMenu::LegendMenu(Subplot *parent) : parent(parent)
{
    titleAction = menu.addAction("Title");
    // Keep graph related actions in list so they can be show/hidden later
    graphActions
            << titleAction

            << menu.addAction(QIcon("://edit"), "Rename", parent,
                [=](){ parent->onLegendMenuRenameTriggered(graphWkPtr); })

            << menu.addAction(QIcon("://color"), "Set Color", parent,
                [=](){ parent->onLegendMenuColorTriggered(graphWkPtr); })

            << menu.addAction(QIcon("://delete"), "Delete", parent,
                [=](){ parent->onLegendMenuDeleteTriggered(graphWkPtr); })

            << menu.addSeparator();

    menu.addAction("Hide Legend", parent, &Subplot::onLegendMenuHideTriggered);
    menu.addAction(QIcon("://properties"), "Properties",
                   parent, &Subplot::onLegendMenuPropertiesTriggered);
}

void Subplot::LegendMenu::show(const QPoint &pos, GraphPtr graph)
{
    graphWkPtr = graph;

    // Title action gets the graph's name and color
    if (graph) {
        titleAction->setText(graph->name());
        titleAction->setIcon(PlotMenu::createColorIcon(graph->color()));
    }
    // Show graph related actions if a graph was specified
    foreach (QAction* action, graphActions) {
        action->setVisible(!graph.isNull());
    }

    menu.popup(parent->mPlot->mapToGlobal(pos));
}
