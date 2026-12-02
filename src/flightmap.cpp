#include "flightmap.h"

#include <QGraphicsPathItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QtMath>

FlightMap::FlightMap(QWidget *parent) : QGraphicsView(parent)
{
    setObjectName("graphicsView");
    setScene(new QGraphicsScene(QRectF(-210, -194, 420, 388), this));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setRenderHint(QPainter::Antialiasing);
    setMinimumHeight(155);
    setAccessibleName(QStringLiteral("Карта и траектория БПЛА"));

    path_ = scene()->addPath({}, QPen(QColor("#69d6c1"), 2, Qt::SolidLine, Qt::RoundCap));
    marker_ = scene()->addPolygon(QPolygonF{QPointF(0, -9), QPointF(7, 7),
        QPointF(0, 4), QPointF(-7, 7)}, QPen(QColor("#c5fff3"), 1.1), QColor("#4bc6af"));
    marker_->hide();
}

void FlightMap::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    fitInView(sceneRect(), Qt::KeepAspectRatio);
}

void FlightMap::drawBackground(QPainter *painter, const QRectF &rect)
{
    painter->fillRect(rect, QColor("#142933"));
    painter->setPen(QPen(QColor("#25414e"), 0));
    for (int x = qFloor(rect.left() / 25) * 25; x < rect.right(); x += 25)
        painter->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    for (int y = qFloor(rect.top() / 25) * 25; y < rect.bottom(); y += 25)
        painter->drawLine(QLineF(rect.left(), y, rect.right(), y));

    painter->setPen(QPen(QColor("#557581"), 0));
    painter->setBrush(Qt::NoBrush);
    painter->drawEllipse(QPointF(0, 0), 5, 5);
    painter->drawLine(QLineF(-9, 0, 9, 0));
    painter->drawLine(QLineF(0, -9, 0, 9));

    painter->setPen(QPen(QColor("#a3c4cf"), 0));
    painter->setFont(QFont("Avenir Next", 9, QFont::DemiBold));
    painter->drawText(QPointF(140, -164), QStringLiteral("С ↑"));
    painter->drawLine(QLineF(140, 155, 190, 155));
    painter->drawLine(QLineF(140, 150, 140, 160));
    painter->drawLine(QLineF(190, 150, 190, 160));
    painter->drawText(QPointF(148, 174), QStringLiteral("50 м"));
}

void FlightMap::updatePosition(double latitude, double longitude)
{
    if (!hasOrigin_) {
        origin_ = {longitude, latitude};
        hasOrigin_ = true;
    }
    constexpr double MetersPerDegree = 111195;
    const QPointF point((longitude - origin_.x()) * MetersPerDegree * qCos(qDegreesToRadians(origin_.y())),
                       (origin_.y() - latitude) * MetersPerDegree);
    if (!points_.isEmpty()) {
        const auto delta = point - points_.last();
        if (QLineF(QPointF(), delta).length() > 0.1)
            marker_->setRotation(qRadiansToDegrees(qAtan2(delta.x(), -delta.y())));
    }
    points_.append(point);
    if (points_.size() > 300)
        points_.removeFirst();
    QPainterPath track;
    track.moveTo(points_.first());
    for (qsizetype i = 1; i < points_.size(); ++i)
        track.lineTo(points_.at(i));
    path_->setPath(track);
    marker_->setPos(point);
    marker_->show();
}

void FlightMap::resetTrack()
{
    hasOrigin_ = false;
    points_.clear();
    path_->setPath({});
    marker_->setRotation(0);
    marker_->hide();
}
