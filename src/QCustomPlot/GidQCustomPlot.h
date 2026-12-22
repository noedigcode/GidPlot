#ifndef GIDQCUSTOMPLOT_H
#define GIDQCUSTOMPLOT_H

#include "qcustomplot.h"


class GidQCustomPlot : public QCustomPlot
{
    Q_OBJECT
public:
    GidQCustomPlot(QWidget *parent = nullptr);

    bool saveSvg(QBuffer* buffer);
};

class GidQCPAxisTickerTime : public QCPAxisTickerTime
{
    Q_GADGET
public:
    bool valueInMs = false;
    QString formattedText(double value)
    {
        return getTickLabel(value, QLocale(), QChar(), 0);
    }
    virtual QString getTickLabel(double tick, const QLocale &locale, QChar formatChar, int precision) override
    {
        if (valueInMs) {
            tick *= 0.001;
        }
        return QCPAxisTickerTime::getTickLabel(tick, locale, formatChar, precision);
    }
};

class GidQCPAxisTickerDateTime : public QCPAxisTickerDateTime
{
    Q_GADGET
public:
    bool valueInMs = false;
    QString formattedText(double value)
    {
      return getTickLabel(value, QLocale(), QChar(), 0);
    }
    virtual QString getTickLabel(double tick, const QLocale &locale, QChar formatChar, int precision) override
    {
        if (valueInMs) {
            tick *= 0.001;
        }
        return QCPAxisTickerDateTime::getTickLabel(tick, locale, formatChar, precision);
    }
};

#endif // GIDQCUSTOMPLOT_H
