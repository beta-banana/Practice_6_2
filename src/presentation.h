#pragma once

#include <QObject>
#include <QString>

class QSoundEffect;
class QWidget;
class QLabel;

void installTheme();
void setTone(QWidget *widget, const QString &tone);
QLabel *label(const QString &text, const char *role, QWidget *parent = nullptr);

