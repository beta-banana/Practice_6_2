#pragma once

#include <QtGlobal>

class QWidget;
class UavSimulator;

QWidget *createSimulatorPanel(UavSimulator &simulator, quint8 systemId, QWidget *parent);
