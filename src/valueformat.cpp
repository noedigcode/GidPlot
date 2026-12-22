#include "valueformat.h"

#include <QLocale>

char ValueFormat::qstringFormatChar()
{
    switch (format) {
    case ValueFormat::PlainValueSignificantDigits:
        return 'g';
        break;
    case ValueFormat::PlainValueFixedAccuracy:
        return 'f';
        break;
    case ValueFormat::PlainValueShortestDouble:
        return 'f';
        break;
    default:
        return 'f';
        break;
    }
}

int ValueFormat::qstringAccuracyValue()
{
    switch (format) {
    case ValueFormat::PlainValueSignificantDigits:
        return accuracy;
        break;
    case ValueFormat::PlainValueFixedAccuracy:
        return accuracy;
        break;
    case ValueFormat::PlainValueShortestDouble:
        return QLocale::FloatingPointShortest;
        break;
    default:
        return 0;
        break;
    }
}

QString ValueFormat::toString() const
{
    switch (format) {
    case ValueFormat::PlainValueSignificantDigits:
        return QString("Plain value, %1 significant digits")
                .arg(accuracy);
        break;
    case ValueFormat::PlainValueFixedAccuracy:
        return QString("Plain value, fixed accuracy of %1")
                .arg(accuracy);
        break;
    case ValueFormat::PlainValueShortestDouble:
        return QString("Plain value, shortest double representation");
        break;
    case ValueFormat::DateTime:
        return QString("Date/Time, %1").arg(formatString);
        break;
    case ValueFormat::TimeRelative:
        return QString("Time relative, %1").arg(formatString);
        break;
    default:
        return QString("Invalid format");
        break;
    }
}

ValueFormat ValueFormat::plainValueSignificantDigits(int accuracy)
{
    ValueFormat f;
    f.format = PlainValueSignificantDigits;
    f.accuracy = accuracy;
    return f;
}

ValueFormat ValueFormat::plainValueFixedAccuracy(int accuracy)
{
    ValueFormat f;
    f.format = PlainValueFixedAccuracy;
    f.accuracy = accuracy;
    return f;
}

ValueFormat ValueFormat::plainValueShortestDouble()
{
    ValueFormat f;
    f.format = PlainValueShortestDouble;
    return f;
}

ValueFormat ValueFormat::dateTime(QString formatString)
{
    ValueFormat f;
    f.format = DateTime;
    f.formatString = formatString;
    return f;
}

ValueFormat ValueFormat::timeRelative(QString formatString)
{
    ValueFormat f;
    f.format = TimeRelative;
    f.formatString = formatString;
    return f;
}

QString ValueFormat::timeRelativeFromDateTimeFormat(QString formatString)
{
    QStringList dayTime;
    if (formatString.contains("d")) {
        dayTime.append("%d");
    }

    QStringList hms;
    if (formatString.contains("h", Qt::CaseInsensitive)) {
        hms.append("%h");
    }
    if (formatString.contains("m")) {
        hms.append("%m");
    }
    if (formatString.contains("s")) {
        hms.append("%s");
    }
    QString timeStr = hms.join(':');

    QStringList time;
    if (!timeStr.isEmpty()) { time.append(timeStr); }
    if (formatString.contains("z")) {
        time.append("%z");
    }
    timeStr = time.join('.');

    if (!timeStr.isEmpty()) {
        dayTime.append(timeStr);
    }

    timeStr = dayTime.join(' ');
    return timeStr;
}

ValueFormatter::ValueFormatter(ValueFormat format)
{
    setFormat(format);
}

void ValueFormatter::setFormat(ValueFormat format)
{
    mFormat = format;

    timeTicker.setTimeFormat(mFormat.formatString);
    timeTicker.valueInMs = format.valueInMs;

    dateTimeTicker.setDateTimeSpec(Qt::UTC);
    dateTimeTicker.setDateTimeFormat(mFormat.formatString);
    dateTimeTicker.valueInMs = format.valueInMs;
}

ValueFormat ValueFormatter::format()
{
    return mFormat;
}

QString ValueFormatter::formatted(double value)
{
    switch (mFormat.format) {
    case ValueFormat::PlainValueSignificantDigits:
        return QString::number(value, mFormat.qstringFormatChar(),
                               mFormat.qstringAccuracyValue());
        break;
    case ValueFormat::PlainValueFixedAccuracy:
        return QString::number(value, mFormat.qstringFormatChar(),
                               mFormat.qstringAccuracyValue());
        break;
    case ValueFormat::PlainValueShortestDouble:
        return QString::number(value, mFormat.qstringFormatChar(),
                               mFormat.qstringAccuracyValue());
        break;
    case ValueFormat::DateTime:
        return dateTimeTicker.formattedText(value);
        break;
    case ValueFormat::TimeRelative:
        return timeTicker.formattedText(value);
        break;
    default:
        return QString();
        break;
    }
}
