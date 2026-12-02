#include "mainwindow.h"
#include "flightmap.h"
#include "simulatorwindow.h"
#include "ui_mainwindow.h"

#include <QAreaSeries>
#include <QChart>
#include <QChartView>
#include <QDoubleSpinBox>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineSeries>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTabWidget>
#include <QValueAxis>
#include <algorithm>
#include <cmath>

namespace {
QFrame *panel(const char *role = "panel")
{
    auto *frame = new QFrame;
    frame->setProperty("role", QString::fromLatin1(role));
    return frame;
}

QVBoxLayout *panelLayout(QFrame *frame)
{
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(17, 15, 17, 15);
    layout->setSpacing(8);
    return layout;
}

QLabel *addMetric(QBoxLayout *row, const QString &caption, const QString &initial)
{
    auto *column = new QVBoxLayout;
    column->setSpacing(2);
    auto *captionLabel=label(caption,"meta"); captionLabel->setMinimumHeight(17);
    column->addWidget(captionLabel);
    auto *value = label(initial, "value");
    value->setMinimumHeight(23);
    column->addWidget(value);
    row->addLayout(column, 1);
    return value;
}
}

MainWindow::MainWindow(quint16 listenPort,QWidget *parent)
    :QMainWindow(parent),ui_(std::make_unique<Ui::MainWindow>()),listenPort_(listenPort) {
    ui_->setupUi(this); buildDashboard();
    // Прокрутка сохраняет читаемость панелей на небольшом экране.
    auto *content=takeCentralWidget();
    auto *scroll=new QScrollArea; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame);
    content->setMinimumWidth(1060); scroll->setWidget(content); setCentralWidget(scroll);
    resize(1200,980); setMinimumSize(900,650);
    connect(&network_,&MyProtocolManager::portChanged,this,&MainWindow::updateLink);
    connect(&network_,&MyProtocolManager::stateChanged,this,&MainWindow::updateLink);
    connect(&network_,&MyProtocolManager::countersChanged,this,&MainWindow::updateCounters);
    connect(&network_,&MyProtocolManager::event,this,&MainWindow::addEvent);
    connect(&network_,&MyProtocolManager::commandChanged,this,[this](const QString &message,const QString &tone){
        commandStatus_->setText(message); setTone(commandStatus_,tone); updateLink();
    });
    connect(&telemetry_,&TelemetryModel::positionChanged,this,&MainWindow::updatePosition);
    updateLink(); updateCounters();
}

MainWindow::~MainWindow() = default;

bool MainWindow::openChannel()
{
    if (!network_.start(listenPort_, true))
        return false;
    listenPort_ = network_.localPort();
    firstSimulator_.setDestinationPort(listenPort_);
    endpoint_->setText(QStringLiteral("UDP 127.0.0.1:%1").arg(listenPort_));
    return true;
}

void MainWindow::startDemo() { openChannel(); updateLink(); }

void MainWindow::showSimulatorControls() {
    if(!simulatorControls_) {
        simulatorControls_=new QDialog(this);
        simulatorControls_->setObjectName("simulatorControlsDialog");
        simulatorControls_->setWindowTitle(QStringLiteral("Вектор · Эмулятор БПЛА 1"));
        auto *layout=new QVBoxLayout(simulatorControls_);
        layout->addWidget(createSimulatorPanel(firstSimulator_,1,simulatorControls_));
        simulatorControls_->resize(540,810);
    }
    simulatorControls_->show(); simulatorControls_->raise(); simulatorControls_->activateWindow();
}

void MainWindow::buildDashboard()
{
    auto *root = ui_->dashboard;
    root->setContentsMargins(26, 19, 26, 19);
    root->setSpacing(14);

    auto *masthead = new QHBoxLayout;
    masthead->addWidget(label(QStringLiteral("◈  Вектор"), "brand"));
    masthead->addSpacing(12);
    masthead->addWidget(label(QStringLiteral("Практика 6 · Вариант 2"), "meta"));
    masthead->addStretch();
    auto *controls = new QPushButton(QStringLiteral("Эмулятор"));
    controls->setObjectName("simulatorControls");
    connect(controls, &QPushButton::clicked, this, &MainWindow::showSimulatorControls);
    masthead->addWidget(controls);
    root->addLayout(masthead);

    auto *header = new QHBoxLayout;
    header->addWidget(label(QStringLiteral("Мониторинг полёта"), "title"));
    header->addStretch();
    linkStatus_ = label({}, "chip");
    linkStatus_->setObjectName("labelLinkStatus");
    header->addWidget(linkStatus_, 0, Qt::AlignVCenter);
    root->addLayout(header);

    auto *body = new QHBoxLayout;
    body->setSpacing(14);
    body->addWidget(buildFlightPanel(), 1);
    auto *sidebar = new QVBoxLayout;
    sidebar->setSpacing(14);
    sidebar->addWidget(buildLinkPanel(), 1);
    sidebar->addWidget(buildCommandPanel());
    body->addLayout(sidebar);
    root->addLayout(body, 1);
    auto *footer = new QHBoxLayout;
    footer->setSpacing(14);
    footer->addWidget(buildJournal(), 1);
    root->addLayout(footer);
}

QWidget *MainWindow::buildFlightPanel()
{
    auto *frame = panel("accent");
    auto *layout = panelLayout(frame);
    auto *head = new QHBoxLayout;
    auto *profile = new QPushButton(QStringLiteral("Профиль высоты"));
    auto *mapButton = new QPushButton(QStringLiteral("Карта"));
    profile->setCheckable(true);
    mapButton->setCheckable(true);
    profile->setChecked(true);
    head->addWidget(profile);
    head->addWidget(mapButton);
    head->addStretch();
    mode_ = label(QStringLiteral("Режим —"), "chip");
    mode_->setObjectName("labelFlightMode");
    head->addWidget(mode_);
    layout->addLayout(head);

    auto *reading = new QHBoxLayout;
    reading->setSpacing(9);
    altitude_ = label(QStringLiteral("—"), "digital");
    altitude_->setObjectName("labelAltitude");
    reading->addWidget(altitude_);
    reading->addWidget(label(QStringLiteral("м над точкой старта"), "meta"), 0, Qt::AlignVCenter);
    reading->addStretch();
    layout->addLayout(reading);

    auto *chart = new QChart;
    chart->setContentsMargins(0, 0, 0, 0);
    chart->setMargins(QMargins(0, 0, 1, 0));
    chart->setBackgroundVisible(false);
    chart->legend()->hide();
    line_ = new QLineSeries;
    line_->setPen(QPen(QColor("#9af3df"), 2.4, Qt::SolidLine, Qt::RoundCap));
    areaBoundary_ = new QLineSeries;
    auto *area = new QAreaSeries(areaBoundary_);
    area->setPen(Qt::NoPen);
    QLinearGradient fill(0, 0, 0, 1);
    fill.setCoordinateMode(QGradient::ObjectBoundingMode);
    fill.setColorAt(0, QColor(100, 235, 206, 110));
    fill.setColorAt(1, QColor(100, 235, 206, 5));
    area->setBrush(fill);
    chart->addSeries(area);
    chart->addSeries(line_);

    timeAxis_ = new QValueAxis;
    heightAxis_ = new QValueAxis;
    timeAxis_->setRange(0, 10);
    timeAxis_->setLabelFormat("%.0f");
    timeAxis_->setTitleText(QStringLiteral("Время, с"));
    timeAxis_->setTitleBrush(QColor("#a7b5ca"));
    heightAxis_->setRange(0, 50);
    heightAxis_->setLabelFormat("%.0f");
    for (auto *axis : {timeAxis_, heightAxis_}) {
        axis->setTickCount(6);
        axis->setLabelsColor(QColor("#b9cddd"));
        axis->setGridLineColor(QColor("#37515c"));
        axis->setLinePenColor(QColor("#40606b"));
    }
    chart->addAxis(timeAxis_, Qt::AlignBottom);
    chart->addAxis(heightAxis_, Qt::AlignLeft);
    area->attachAxis(timeAxis_);
    area->attachAxis(heightAxis_);
    line_->attachAxis(timeAxis_);
    line_->attachAxis(heightAxis_);
    auto *view = new QChartView(chart);
    view->setObjectName("chartView");
    view->setStyleSheet("background: transparent; border: none;");
    view->setRenderHint(QPainter::Antialiasing);
    view->setMinimumHeight(155);
    auto *surfaces = new QStackedWidget;
    map_ = new FlightMap;
    surfaces->addWidget(view);
    surfaces->addWidget(map_);
    layout->addWidget(surfaces, 1);
    const auto showSurface = [profile, mapButton, surfaces](int index) {
        surfaces->setCurrentIndex(index);
        profile->setChecked(index == 0);
        mapButton->setChecked(index == 1);
    };
    connect(profile, &QPushButton::clicked, this, [showSurface] { showSurface(0); });
    connect(mapButton, &QPushButton::clicked, this, [showSurface] { showSurface(1); });
    auto *coordinates = new QHBoxLayout;
    latitude_ = addMetric(coordinates, QStringLiteral("Широта"), QStringLiteral("—"));
    latitude_->setObjectName("labelLatitude");
    longitude_ = addMetric(coordinates, QStringLiteral("Долгота"), QStringLiteral("—"));
    longitude_->setObjectName("labelLongitude");
    layout->addLayout(coordinates);
    return frame;
}

QWidget *MainWindow::buildLinkPanel()
{
    auto *frame = panel();
    frame->setMinimumWidth(410);
    auto *layout = panelLayout(frame);
    layout->addWidget(label(QStringLiteral("Канал MyProtocol"), "section"));
    endpoint_ = label(QStringLiteral("UDP 127.0.0.1:%1").arg(listenPort_), "meta");
    layout->addWidget(endpoint_);
    auto *row = new QHBoxLayout;
    received_ = addMetric(row, QStringLiteral("Принято"), "0");
    lost_ = addMetric(row, QStringLiteral("Потеряно"), "0");
    errors_ = addMetric(row, QStringLiteral("Ошибки CRC/формата"), "0");
    errors_->setObjectName("labelErrors");
    layout->addLayout(row);
    auto *validation=new QHBoxLayout;
    rejected_=addMetric(validation,QStringLiteral("Отклонено"),"0");
    quarantined_=addMetric(validation,QStringLiteral("Карантин"),"0");
    rejectionRate_=addMetric(validation,QStringLiteral("Отбраковка"),"0 %");
    layout->addLayout(validation);
    dataTrust_=label(QStringLiteral("Нет свежих данных"),"status");
    dataTrust_->setObjectName("labelDataTrust"); layout->addWidget(dataTrust_);
    auto *quality = new QHBoxLayout;
    pps_ = addMetric(quality, QStringLiteral("Пакетов в секунду"), "0");
    packetAge_ = addMetric(quality, QStringLiteral("С последнего пакета"), QStringLiteral("—"));
    layout->addLayout(quality);
    auto *endpoint = new QHBoxLayout;
    sender_ = addMetric(endpoint, QStringLiteral("Отправитель"), QStringLiteral("—"));
    sender_->setObjectName("labelSender");
    lastPacket_ = addMetric(endpoint, QStringLiteral("Последний пакет"), QStringLiteral("—"));
    layout->addLayout(endpoint);
    layout->addStretch();
    channel_ = new QPushButton;
    channel_->setProperty("role", "primary");
    channel_->setMinimumHeight(36);
    connect(channel_, &QPushButton::clicked, this, [this] {
        if (network_.isOpen()) {
            network_.stop();
        } else if (openChannel()) {
            hadLink_ = false;
            resetPlot();
            updateLink();
        }
    });
    layout->addWidget(channel_);
    return frame;
}

QWidget *MainWindow::buildCommandPanel()
{
    auto *frame = panel();
    auto *layout = panelLayout(frame);
    commandTitle_ = label(QStringLiteral("Команды эмулятору"), "section");
    layout->addWidget(commandTitle_);
    arm_=new QPushButton(QStringLiteral("Подготовить")); arm_->setObjectName("btnArm");
    layout->addWidget(arm_);
    connect(arm_,&QPushButton::clicked,this,[this]{ network_.sendCommand(MyProtocol::Arm); });
    auto *height = new QHBoxLayout;
    height->addWidget(label(QStringLiteral("Целевая высота"), "meta"), 1);
    target_ = new QDoubleSpinBox;
    target_->setObjectName("spinTakeoffAltitude");
    target_->setRange(10, 500);
    target_->setSingleStep(10);
    target_->setDecimals(0);
    target_->setSuffix(QStringLiteral(" м"));
    target_->setValue(50);
    target_->setMinimumWidth(80);
    height->addWidget(target_);
    layout->addLayout(height);

    auto *actions = new QHBoxLayout;
    takeoff_ = new QPushButton(QStringLiteral("Взлёт"));
    takeoff_->setObjectName("btnTakeoff");
    takeoff_->setProperty("role", "primary");
    land_ = new QPushButton(QStringLiteral("Посадка"));
    land_->setObjectName("btnLand");
    actions->addWidget(takeoff_, 1);
    actions->addWidget(land_, 1);
    layout->addLayout(actions);
    connect(takeoff_, &QPushButton::clicked, this, [this] { network_.sendTakeoff(target_->value()); });
    connect(land_, &QPushButton::clicked, &network_, &MyProtocolManager::sendLand);

    auto *extra=new QHBoxLayout;
    return_=new QPushButton(QStringLiteral("Возврат")); return_->setObjectName("btnReturn");
    stop_=new QPushButton(QStringLiteral("Стоп")); stop_->setObjectName("btnStop");
    parameters_=new QPushButton(QStringLiteral("Параметры")); parameters_->setObjectName("btnParameters");
    extra->addWidget(return_); extra->addWidget(stop_); extra->addWidget(parameters_); layout->addLayout(extra);
    connect(return_,&QPushButton::clicked,this,[this]{ network_.sendCommand(MyProtocol::Return); });
    connect(stop_,&QPushButton::clicked,this,[this]{ network_.sendCommand(MyProtocol::Stop); });
    connect(parameters_,&QPushButton::clicked,this,[this]{ network_.sendCommand(MyProtocol::GetParameters); });
    commandStatus_ = label(QStringLiteral("Команд пока нет"), "status");
    commandStatus_->setObjectName("labelCommandStatus");
    commandStatus_->setWordWrap(true);
    commandStatus_->setMinimumHeight(31);
    layout->addWidget(commandStatus_);
    return frame;
}

QWidget *MainWindow::buildJournal()
{
    auto *frame = panel();
    auto *layout = panelLayout(frame);
    auto *header = new QHBoxLayout;
    header->addWidget(label(QStringLiteral("Журнал событий"), "section"));
    header->addStretch();
    auto *clear = new QPushButton(QStringLiteral("Очистить"));
    header->addWidget(clear);
    layout->addLayout(header);
    journal_ = new QListWidget;
    journal_->setObjectName("listCommandLog");
    journal_->setFixedHeight(125);
    journal_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    journal_->setTextElideMode(Qt::ElideRight);
    layout->addWidget(journal_);
    connect(clear, &QPushButton::clicked, journal_, &QListWidget::clear);
    return frame;
}





void MainWindow::updateLink() {
    const auto link=network_.linkState();
    linkStatus_->setText(linkName(link));
    setTone(linkStatus_,link==LinkState::Normal?"ok":link==LinkState::Degraded?"warn":link==LinkState::Recovering?"info":"error");
    channel_->setText(network_.isOpen()?QStringLiteral("Закрыть канал"):QStringLiteral("Открыть канал"));
    const auto updateButton=[this](QPushButton *button,quint16 command) {
        button->setEnabled(network_.canCommand(command)); button->setToolTip(network_.commandProblem(command));
    };
    updateButton(arm_,MyProtocol::Arm); updateButton(takeoff_,MyProtocol::Takeoff);
    updateButton(land_,MyProtocol::Land); updateButton(return_,MyProtocol::Return);
    updateButton(stop_,MyProtocol::Stop); updateButton(parameters_,MyProtocol::GetParameters);
    mode_->setText(modeName(network_.mode()));
    setTone(mode_,network_.mode()==FlightMode::Fault?"error":network_.mode()==FlightMode::Idle?"idle":network_.mode()==FlightMode::Armed?"warn":"ok");
    updateCounters();
}

void MainWindow::updateCounters() {
    received_->setText(QString::number(network_.received())); lost_->setText(QString::number(network_.lost()));
    errors_->setText(QString::number(network_.errors())); rejected_->setText(QString::number(network_.rejected()));
    quarantined_->setText(QString::number(network_.quarantinedPackets()));
    rejectionRate_->setText(QString::number(network_.rejectionPercent(),'f',1)+" %");
    pps_->setNum(network_.packetsPerSecond());
    const auto age=network_.packetAgeMs();
    packetAge_->setText(age>=0?QString::number(age/1000.0,'f',1)+QStringLiteral(" с"):QStringLiteral("—"));
    sender_->setText(network_.peerText());
    lastPacket_->setText(telemetry_.hasData()?telemetry_.lastPacket().toString("HH:mm:ss"):QStringLiteral("—"));
    dataTrust_->setText(network_.quarantined()?QStringLiteral("Данные недоверенные: карантин 10 с"):
                        !network_.telemetryFresh()?QStringLiteral("Нет свежих данных; показаны последние значения"):QStringLiteral("Телеметрия проверена"));
    setTone(dataTrust_,network_.quarantined()?"error":!network_.telemetryFresh()?"warn":"ok");
}

void MainWindow::updatePosition()
{
    map_->updatePosition(telemetry_.latitude(), telemetry_.longitude());
    altitude_->setText(QString::number(telemetry_.altitude(), 'f', 1));
    latitude_->setText(QString::number(telemetry_.latitude(), 'f', 7) + "°");
    longitude_->setText(QString::number(telemetry_.longitude(), 'f', 7) + "°");
    if (!plotTime_.isValid())
        plotTime_.start();
    const double seconds = plotTime_.elapsed() / 1000.0;
    for (auto *series : {line_, areaBoundary_}) {
        series->append(seconds, telemetry_.altitude());
        if (series->count() > 300)
            series->remove(0);
    }
    const double right = qMax(10.0, std::ceil(seconds / 5.0) * 5.0);
    timeAxis_->setRange(qMax(0.0, right - 30.0), right);
    if (telemetry_.altitude() > heightAxis_->max() * 0.9)
        heightAxis_->setMax(std::ceil((telemetry_.altitude() + 15.0) / 25.0) * 25.0);
}

void MainWindow::resetPlot()
{
    map_->resetTrack();
    line_->clear();
    areaBoundary_->clear();
    plotTime_.invalidate();
    timeAxis_->setRange(0, 10);
    heightAxis_->setRange(0, 50);
}

void MainWindow::addEvent(const QString &category, const QString &message)
{
    const QString time = QTime::currentTime().toString("HH:mm:ss");
    QString type = QStringLiteral("Канал");
    QColor color("#b9cddd");
    if (category == "error") {
        type = QStringLiteral("Ошибка");
        color = QColor("#ffc0c6");
    } else if (category == "warn") {
        type = QStringLiteral("Предупреждение");
        color = QColor("#ffda97");
    } else if (category == "connected") {
        color = QColor("#a5f8e4");
    } else if (category == "ok") {
        type = QStringLiteral("Подтверждение");
        color = QColor("#a5f8e4");
    } else if (category == "cmd") {
        type = QStringLiteral("Команда");
    }
    auto *entry = new QListWidgetItem(QStringLiteral("%1   ·   %2   ·   %3").arg(time, type, message));
    entry->setForeground(color);
    entry->setToolTip(entry->text());
    journal_->insertItem(0, entry);
    if (journal_->count() > 200)
        delete journal_->takeItem(200);
}
