#include "presentation.h"

#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QStyle>

void installTheme()
{
    QApplication::setStyle("Fusion");
    QFile theme(":/style.qss");
    if (theme.open(QIODevice::ReadOnly))
        qApp->setStyleSheet(QString::fromUtf8(theme.readAll()));
}

void setTone(QWidget *widget, const QString &tone)
{
    if (widget->property("tone").toString() == tone)
        return;
    widget->setProperty("tone", tone);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QLabel *label(const QString &text, const char *role, QWidget *parent)
{
    auto *widget = new QLabel(text, parent);
    widget->setProperty("role", QString::fromLatin1(role));
    return widget;
}

