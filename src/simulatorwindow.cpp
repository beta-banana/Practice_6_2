#include "simulatorwindow.h"
#include "network.h"
#include "presentation.h"

#include <QFrame>
#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <array>
#include <cmath>

namespace {
class Altimeter final : public QWidget {
public:
    explicit Altimeter(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(190);
        setAccessibleName(QStringLiteral("Индикатор высоты"));
    }

    void setReading(double altitude, bool running)
    {
        altitude_ = altitude;
        running_ = running;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF center(width() * 0.5, height() * 0.50);
        const double radius = qMin(width(), height()) * 0.40;
        const QColor mint = running_ ? QColor("#a3f4df") : QColor("#92a3bb");
        QRadialGradient glow(center, radius * 1.27);
        glow.setColorAt(0, QColor(67, 144, 135, 44));
        glow.setColorAt(1, QColor(67, 144, 135, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(center, radius * 1.27, radius * 1.27);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#3a5368"), 1));
        p.drawEllipse(center, radius * 0.73, radius * 0.73);
        for (int tick = 0; tick <= 50; ++tick) {
            constexpr double pi = 3.141592653589793;
            const double angle = (135.0 + tick * 5.4) * pi / 180;
            const QPointF unit(std::cos(angle), std::sin(angle));
            const bool major = tick % 5 == 0;
            p.setPen(QPen(tick * 10 <= altitude_ && running_ ? mint : QColor("#516479"),
                          major ? 2 : 1, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(center + unit * (radius - (major ? 11 : 6)), center + unit * radius);
        }
        p.setPen(mint);
        p.setFont(QFont("Menlo", 29, QFont::DemiBold));
        p.drawText(QRectF(center.x() - radius, center.y() - 33, radius * 2, 48),
                   Qt::AlignCenter, running_ ? QString::number(altitude_, 'f', 1) : QStringLiteral("—"));
        p.setPen(QColor("#a7b5ca"));
        p.setFont(QFont("Avenir Next", 11));
        p.drawText(QRectF(center.x() - radius, center.y() + 15, radius * 2, 23),
                   Qt::AlignCenter, QStringLiteral("Высота, м"));
    }

private:
    double altitude_ = 0;
    bool running_ = false;
};

class SimulatorWindow final : public QWidget {
public:
    SimulatorWindow(UavSimulator &simulator, quint8 systemId, QWidget *parent)
        : QWidget(parent), sim_(simulator)
    {
        setObjectName("simulator");
        setWindowTitle(QStringLiteral("Вектор · Эмулятор БПЛА"));
        resize(505, 790);


        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(22, 18, 22, 18);
        root->setSpacing(10);
        auto *mast = new QHBoxLayout;
        mast->addWidget(label(QStringLiteral("◈  Вектор"), "brand"));
        mast->addStretch();
        status_ = label(QStringLiteral("○  Остановлен"), "chip");
        mast->addWidget(status_);
        root->addLayout(mast);
        root->addWidget(label(QStringLiteral("Эмулятор БПЛА"), "title"));
        root->addWidget(label(QStringLiteral("System ID %1   /   MyProtocol v1   /   10 Гц").arg(systemId), "meta"));

        auto *flight = new QFrame;
        flight->setProperty("role", "accent");
        auto *flightLayout = new QVBoxLayout(flight);
        flightLayout->setContentsMargins(12, 0, 12, 10);
        flightLayout->setSpacing(0);
        dial_ = new Altimeter;
        flightLayout->addWidget(dial_, 1);
        packets_ = label(QStringLiteral("Передано телеметрических пакетов: 0"), "meta");
        packets_->setAlignment(Qt::AlignCenter);
        flightLayout->addWidget(packets_);
        root->addWidget(flight, 1);

        channel_ = new QPushButton(QStringLiteral("Запустить передачу"));
        channel_->setObjectName(QStringLiteral("simulatorTransmission%1").arg(systemId));
        channel_->setProperty("role", "primary");
        root->addWidget(channel_);
        connect(channel_, &QPushButton::clicked, this, [this] {
            if (sim_.running())
                sim_.stop();
            else
                sim_.start(sim_.destinationPort());
        });

        root->addWidget(label(QStringLiteral("Сценарии отказа"), "section"));
        auto *faults = new QGridLayout;
        faults->setSpacing(7);
        corrupt_ = new QPushButton(QStringLiteral("Повредить пакет"));
        corrupt_->setObjectName("simCorrupt");
        skip_ = new QPushButton(QStringLiteral("Пропустить два пакета"));
        auto *silent = new QPushButton(QStringLiteral("Подавить ACK"));
        auto *sensor = new QPushButton(QStringLiteral("Отказ датчика"));
        silent->setCheckable(true);
        sensor->setCheckable(true);
        sensor->setObjectName("simSensorFault");
        for (auto *button : {corrupt_, skip_, silent, sensor})
            button->setMinimumHeight(35);
        faults->addWidget(corrupt_, 0, 0);
        faults->addWidget(skip_, 0, 1);
        faults->addWidget(silent, 1, 0);
        faults->addWidget(sensor, 1, 1);
        auto *bad=new QPushButton(QStringLiteral("Испортить координаты"));
        auto *jump=new QPushButton(QStringLiteral("Прыжок высоты"));
        auto *three=new QPushButton(QStringLiteral("Три плохих пакета")); three->setObjectName("simBadThree");
        auto *hold=new QPushButton(QStringLiteral("Задержать взлёт")); hold->setCheckable(true);
        faults->addWidget(bad,2,0); faults->addWidget(jump,2,1); faults->addWidget(three,3,0); faults->addWidget(hold,3,1);
        connect(bad,&QPushButton::clicked,this,[this]{sim_.badCoordinates();});
        connect(three,&QPushButton::clicked,this,[this]{sim_.badCoordinates(3);});
        connect(jump,&QPushButton::clicked,&sim_,&UavSimulator::jumpAltitude);
        connect(hold,&QPushButton::toggled,&sim_,&UavSimulator::setHoldTakeoff);
        root->addLayout(faults);
        auto *ack=new QComboBox; ack->setObjectName("ackPolicy");
        ack->addItems({QStringLiteral("ACK с вероятностью 50%"),QStringLiteral("ACK всегда"),QStringLiteral("Без ACK")});
        root->addWidget(ack);
        connect(ack,&QComboBox::currentIndexChanged,this,[this,silent](int index){
            const QSignalBlocker blocker(silent); silent->setChecked(index==2);
            sim_.setAckPolicy(index==0?UavSimulator::AckPolicy::Random50:index==1?UavSimulator::AckPolicy::Always:UavSimulator::AckPolicy::Never);
        });
        connect(silent,&QPushButton::toggled,this,[ack](bool enabled){ack->setCurrentIndex(enabled?2:0);});

        auto *events = new QListWidget;
        events->setAccessibleName(QStringLiteral("Журнал эмулятора"));
        events->setFixedHeight(82);
        root->addWidget(events);
        connect(&sim_, &UavSimulator::event, this, [events](const QString &event) {
            events->insertItem(0, QStringLiteral("%1   ·   %2").arg(QTime::currentTime().toString("HH:mm:ss"), event));
            if (events->count() > 100)
                delete events->takeItem(100);
        });
        connect(corrupt_, &QPushButton::clicked, &sim_, &UavSimulator::corruptNext);
        connect(skip_, &QPushButton::clicked, &sim_, &UavSimulator::skipTwo);
        connect(sensor, &QPushButton::toggled, &sim_, &UavSimulator::setFault);
        connect(&sim_, &UavSimulator::stateChanged, this, &SimulatorWindow::updateState);
        connect(&sim_, &UavSimulator::telemetrySent, this, [this](double altitude, quint64 count) {
            dial_->setReading(altitude, true);
            packets_->setText(QStringLiteral("Передано телеметрических пакетов: %1").arg(count));
        });
        updateState();
    }

private:
    void updateState()
    {
        const bool running = sim_.running();
        status_->setText(running ? QStringLiteral("●  Передаёт") : QStringLiteral("○  Остановлен"));
        setTone(status_, running ? "ok" : "idle");
        channel_->setText(running ? QStringLiteral("Остановить передачу") : QStringLiteral("Запустить передачу"));
        corrupt_->setEnabled(running);
        skip_->setEnabled(running);
        dial_->setReading(sim_.altitude(), running);
    }

    UavSimulator &sim_;
    Altimeter *dial_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *packets_ = nullptr;
    QPushButton *channel_ = nullptr;
    QPushButton *corrupt_ = nullptr;
    QPushButton *skip_ = nullptr;
};
}

QWidget *createSimulatorPanel(UavSimulator &simulator, quint8 systemId, QWidget *parent)
{
    return new SimulatorWindow(simulator, systemId, parent);
}
