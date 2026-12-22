#ifndef VALUEFORMAT_H
#define VALUEFORMAT_H

#include "QCustomPlot/GidQCustomPlot.h"

#include <QString>
#include <QScopedPointer>

class ValueFormat
{
public:

    enum Format {
        PlainValueSignificantDigits,
        PlainValueFixedAccuracy,
        PlainValueShortestDouble,
        DateTime,
        TimeRelative};

    Format format = PlainValueSignificantDigits;
    int accuracy = 6;
    QString formatString;
    bool valueInMs = false;

    char qstringFormatChar();
    int qstringAccuracyValue();

    QString toString() const;

    static ValueFormat plainValueSignificantDigits(int accuracy);
    static ValueFormat plainValueFixedAccuracy(int accuracy);
    static ValueFormat plainValueShortestDouble();
    static ValueFormat dateTime(QString formatString);
    static ValueFormat timeRelative(QString formatString);

    static QString timeRelativeFromDateTimeFormat(QString formatString);
};

class ValueFormatter
{
public:
    ValueFormatter() {}
    ValueFormatter(ValueFormat format);

    void setFormat(ValueFormat format);
    ValueFormat format();

    QString formatted(double value);

private:
    ValueFormat mFormat;

    GidQCPAxisTickerTime timeTicker;
    GidQCPAxisTickerDateTime dateTimeTicker;
};

#endif // VALUEFORMAT_H
