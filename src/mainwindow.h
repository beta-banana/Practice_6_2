#pragma once

#include "network.h"
#include "presentation.h"

#include <QMainWindow>
#include <memory>

class FlightMap;
class QDialog;
class QDoubleSpinBox;
class QLabel;
class QLineSeries;
class QListWidget;
class QPushButton;
class QValueAxis;
class QTableWidget;
namespace Ui { class MainWindow; }

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(quint16 listenPort = 14540, QWidget *parent = nullptr);
    ~MainWindow() override;
    void startDemo();
    quint16 localPort() const { return network_.localPort(); }

private:
    void buildDashboard();
    QWidget *buildFlightPanel();
    QWidget *buildLinkPanel();
    QWidget *buildCommandPanel();
    QWidget *buildJournal();
    bool openChannel();
    void showSimulatorControls();
    void updateLink();
    void updateCounters();
    void updatePosition();
    void resetPlot();
    void addEvent(const QString &category, const QString &message);

    std::unique_ptr<Ui::MainWindow> ui_;
    TelemetryModel telemetry_;
    MyProtocolManager network_{telemetry_};
    UavSimulator firstSimulator_;
    quint16 listenPort_;
    QDialog *simulatorControls_ = nullptr;
    QLabel *endpoint_ = nullptr;
    QLabel *linkStatus_ = nullptr;
    QLabel *sender_ = nullptr;
    QLabel *received_ = nullptr;
    QLabel *lost_ = nullptr;
    QLabel *errors_ = nullptr;
    QLabel *lastPacket_ = nullptr;
    QLabel *pps_ = nullptr;
    QLabel *packetAge_ = nullptr;
    QLabel *mode_ = nullptr;
    QLabel *altitude_ = nullptr;
    QLabel *latitude_ = nullptr;
    QLabel *longitude_ = nullptr;
    QLabel *commandStatus_ = nullptr;
    QLineSeries *line_ = nullptr;
    QLineSeries *areaBoundary_ = nullptr;
    QValueAxis *timeAxis_ = nullptr;
    QValueAxis *heightAxis_ = nullptr;
    QElapsedTimer plotTime_;
    QPushButton *channel_ = nullptr;
    QPushButton *takeoff_ = nullptr;
    QPushButton *land_ = nullptr;
    QDoubleSpinBox *target_ = nullptr;
    QListWidget *journal_ = nullptr;
    QLabel *commandTitle_ = nullptr;
    QLabel *rejected_ = nullptr;
    QLabel *quarantined_ = nullptr;
    QLabel *rejectionRate_ = nullptr;
    QLabel *dataTrust_ = nullptr;
    QPushButton *arm_ = nullptr;
    QPushButton *return_ = nullptr;
    QPushButton *stop_ = nullptr;
    QPushButton *parameters_ = nullptr;
    FlightMap *map_ = nullptr;
    bool hadLink_ = false;
};
