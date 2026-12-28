#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif
#include "channelvaluepanel.h"
#include <QFont>
#include <QFontMetrics>
#include <QPainterPath>

ChannelvaluePanel::ChannelvaluePanel(QWidget *parent) : QWidget(parent)
{
    value = hShearValue = vShearValue = 0.0;
    radiusInner = 65.0;
    radiusOuter = 76.25;
    radiusHalo = 87.5;
    colorOuterFrame = QColor(50, 154, 255, 250);
    colorInnerStart = QColor(50, 154, 255, 180);
    colorInnerEnd = QColor(50, 154, 255, 70);
    colorOuterStart = QColor(50, 154, 255, 150);
    colorOuterEnd = QColor(50, 154, 255, 200);
    colorHaloStart = QColor(100, 180, 255, 80);
    colorHaloEnd = QColor(30, 80, 120, 20);

    hShearAnimation = new QPropertyAnimation(this, "hShearValue");
    vShearAnimation = new QPropertyAnimation(this, "vShearValue");

}
ChannelvaluePanel::~ChannelvaluePanel()
{
    hShearAnimation->stop();
    vShearAnimation->stop();
    delete hShearAnimation;
    delete vShearAnimation;
}

void ChannelvaluePanel::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.setPen(Qt::NoPen);

    const QRectF card = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    if (card.width() < 8.0 || card.height() < 8.0) {
        return;
    }

    const int channel = channelnumindex > 0 ? int(channelnumindex) : 0;
    const int moduleIdx = channel > 0 ? (channel - 1) / 4 : 0;
    static const QColor accents[3] = {
        QColor(QStringLiteral("#2F7FB5")),
        QColor(QStringLiteral("#2A9D8F")),
        QColor(QStringLiteral("#6B7FD1"))
    };
    static const QColor accentsSoft[3] = {
        QColor(QStringLiteral("#EAF4FC")),
        QColor(QStringLiteral("#E7F6F3")),
        QColor(QStringLiteral("#EEF0FC"))
    };
    const int accentIdx = qBound(0, moduleIdx, 2);
    const QColor accent = accents[accentIdx];
    const QColor accentSoft = accentsSoft[accentIdx];

    // 白色圆角卡片 + 顶部细分色带
    QPainterPath cardPath;
    cardPath.addRoundedRect(card, 10.0, 10.0);
    painter.fillPath(cardPath, QColor(QStringLiteral("#FFFFFF")));
    painter.save();
    painter.setClipPath(cardPath);
    painter.fillRect(QRectF(card.left(), card.top(), card.width(), 4.0), accent);
    painter.restore();

    painter.setPen(QPen(QColor(QStringLiteral("#D8E7F2")), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(cardPath);

    const qreal w = card.width();
    const qreal h = card.height();

    // 左上角通道徽标 CH 01
    const QString chText = channel > 0
            ? QStringLiteral("CH %1").arg(channel, 2, 10, QLatin1Char('0'))
            : QStringLiteral("CH --");
    QFont badgeFont(QStringLiteral("Microsoft YaHei"));
    badgeFont.setPixelSize(12);
    badgeFont.setBold(true);
    painter.setFont(badgeFont);
    const QFontMetrics badgeFm(badgeFont);
    const qreal badgeW = qMax<qreal>(46.0, badgeFm.width(chText) + 18.0);
    const QRectF badgeRect(card.left() + 12.0, card.top() + 14.0, badgeW, 22.0);
    QPainterPath badgePath;
    badgePath.addRoundedRect(badgeRect, 11.0, 11.0);
    painter.fillPath(badgePath, accentSoft);
    painter.setPen(accent);
    painter.drawText(badgeRect, Qt::AlignCenter, chText);

    // 右上角说明文字
    QFont capFont(QStringLiteral("Microsoft YaHei"));
    capFont.setPixelSize(12);
    painter.setFont(capFont);
    painter.setPen(QColor(QStringLiteral("#7C9CB3")));
    const QRectF capRect(card.right() - 72.0, badgeRect.top(), 60.0, badgeRect.height());
    painter.drawText(capRect, Qt::AlignRight | Qt::AlignVCenter,
                     QString::fromUtf8("实时值"));

    // 中央大号读数
    const QString valueText = QString::number(qRound(value));
    QFont valueFont(QStringLiteral("Microsoft YaHei"));
    int valuePx = qBound(24, int(h * 0.32), 40);
    valueFont.setBold(true);
    for (; valuePx > 16; --valuePx) {
        valueFont.setPixelSize(valuePx);
        if (QFontMetrics(valueFont).width(valueText) <= int(w - 24.0)) {
            break;
        }
    }
    painter.setFont(valueFont);
    painter.setPen(QColor(QStringLiteral("#16324A")));
    const QRectF valueRect(card.left() + 8.0, card.top() + h * 0.27,
                           w - 16.0, h * 0.36);
    painter.drawText(valueRect, Qt::AlignCenter, valueText);

    // 通道名称
    QFont labelFont(QStringLiteral("Microsoft YaHei"));
    labelFont.setPixelSize(12);
    painter.setFont(labelFont);
    painter.setPen(QColor(QStringLiteral("#6E8CA3")));
    const QString chLabel = channel > 0
            ? QString::fromUtf8("通道 %1").arg(channel)
            : QString::fromUtf8("通道");
    const QRectF labelRect(card.left() + 8.0, card.top() + h * 0.63,
                           w - 16.0, 20.0);
    painter.drawText(labelRect, Qt::AlignHCenter | Qt::AlignTop, chLabel);

    // 底部量程条（0–4095）
    const qreal barMargin = 14.0;
    const QRectF track(card.left() + barMargin, card.bottom() - 18.0,
                       w - barMargin * 2.0, 4.0);
    if (track.width() > 8.0) {
        QPainterPath trackPath;
        trackPath.addRoundedRect(track, 2.0, 2.0);
        painter.fillPath(trackPath, QColor(QStringLiteral("#E8F1F8")));

        const qreal ratio = qBound(0.0, value / 4095.0, 1.0);
        if (ratio > 0.0) {
            const QRectF fillRect(track.left(), track.top(),
                                  qMax<qreal>(4.0, track.width() * ratio),
                                  track.height());
            QPainterPath fillPath;
            fillPath.addRoundedRect(fillRect, 2.0, 2.0);
            painter.fillPath(fillPath, accent);
        }
    }
}

void ChannelvaluePanel::drawOuterGradient(QPainter *painter)
{
    if(radiusHalo <= radiusOuter)
        return;

    painter->save();

    QRectF rectangle(0-radiusHalo, 0-radiusHalo, radiusHalo*2, radiusHalo*2);
    QPen framePen(colorOuterFrame);
    framePen.setWidthF(1.5f);
    painter->setPen(framePen);
    painter->drawEllipse(rectangle);

    painter->setPen(Qt::NoPen);

    QPainterPath smallCircle;
    QPainterPath bigCircle;

    float radius = radiusOuter;
    smallCircle.addEllipse(-radius, -radius, radius * 2, radius * 2);
    radius += (radiusHalo - radiusOuter);
    bigCircle.addEllipse(-radius, -radius, radius * 2, radius * 2);

    //大圆抛去小圆部分
    QPainterPath gradientPath = bigCircle - smallCircle;
    QRadialGradient gradient(0, 0, radius, 0, 0);
    //gradient.setSpread(QGradient::ReflectSpread);

    gradient.setColorAt(0.85, colorOuterStart);
    gradient.setColorAt(0.98, colorOuterEnd);
    painter->setBrush(gradient);
    painter->drawPath(gradientPath);

    painter->restore();
}
void ChannelvaluePanel::drawInnerGradient(QPainter *painter)
{
    if(radiusOuter <= radiusInner)
        return;

    painter->save();
    painter->setPen(Qt::NoPen);

    QPainterPath smallCircle;
    QPainterPath bigCircle;

    float radius = radiusInner;
    smallCircle.addEllipse(-radius, -radius, radius * 2, radius * 2);
    radius += (radiusOuter - radiusInner);
    bigCircle.addEllipse(-radius, -radius, radius * 2, radius * 2);

    //大圆抛去小圆部分
    QPainterPath gradientPath = bigCircle - smallCircle;
    QRadialGradient gradient(0, 0, radius, 0, 0);
    //gradient.setSpread(QGradient::ReflectSpread);

    gradient.setColorAt(0.7, colorInnerStart);
    gradient.setColorAt(1, colorInnerEnd);
    painter->setBrush(gradient);
    painter->drawPath(gradientPath);

    painter->restore();
}

void ChannelvaluePanel::drawOuterHalo(QPainter *painter)
{
    painter->save();
    painter->setPen(Qt::NoPen);

    QPainterPath smallCircle;
    QPainterPath bigCircle;

    float radius = radiusHalo;
    smallCircle.addEllipse(-radius, -radius, radius * 2, radius * 2);
    radius += (100.0 - radiusHalo);
    bigCircle.addEllipse(-radius, -radius, radius * 2, radius * 2);

    //大圆抛去小圆部分
    QPainterPath gradientPath = bigCircle - smallCircle;
    QRadialGradient gradient(0, 0, 100, 0, 0);
    gradient.setSpread(QGradient::ReflectSpread);

    gradient.setColorAt(radiusHalo/100, colorHaloStart);
    gradient.setColorAt(1, colorHaloEnd);
    painter->setBrush(gradient);
    painter->drawPath(gradientPath);

    painter->restore();
}

void ChannelvaluePanel::drawScale(QPainter *painter)
{
    float radius = 85;
    painter->save();
    painter->setPen(QColor(255, 255, 255));

    painter->rotate(30);
    int steps = (30);
    double angleStep = (360.0 - 60) / steps;
    QPen pen = painter->pen();
    pen.setCapStyle(Qt::RoundCap);

    for (int i = 0; i <= steps; i++) {
        if (i % 3 == 0) {
            pen.setWidthF(1.5);
            painter->setPen(pen);
            QLineF line(0.0f, radius - 8.0f, 0.0f, radius);
            painter->drawLine(line);
        } else {
            pen.setWidthF(0.5);
            painter->setPen(pen);
            QLineF line(0.0f, radius - 3.0f, 0.0f, radius);
            painter->drawLine(line);
        }

        painter->rotate(angleStep);
    }

    painter->restore();
}

void ChannelvaluePanel::drawScaleNum(QPainter *painter)
{
    float radius = 95.0f;
    painter->save();
    painter->setPen(QColor(255, 69, 0)); //刻度值颜色
	painter->setFont(QFont("Arial", 9, -1, true));
    double startRad = (330 - 90) * (M_PI / 180);
    double deltaRad = (300) * (M_PI / 180) / 10;

    for (int i = 0; i <= 10; i++) {
        double sina = sin(startRad - i * deltaRad);
        double cosa = cos(startRad - i * deltaRad);
        double value = 1.0 * i * ((3000) / 10);//刻度值范围

        QString strValue = QString("%1").arg((double)value, 0, 'f', 0);
        double textWidth = fontMetrics().width(strValue);
        double textHeight = fontMetrics().height();
        int x = radius * cosa - textWidth / 2;
        int y = -radius * sina + textHeight / 4;
        painter->drawText(x, y, strValue);
    }

    painter->restore();
}

void ChannelvaluePanel::drawPointer(QPainter *painter)
{
    painter->save();

    float radius = 83.0;
    painter->rotate(30 + int(value*1000));
    QPen pen = painter->pen();
    pen.setWidthF(2.0);
    //pen.setColor(QColor(50, 154, 255, 200));
    pen.setColor(QColor(50, 54, 55));
    painter->setPen(pen);
    QLineF line(0.0f, 0.0f, 0.0f, radius);
    painter->drawLine(line);

    painter->restore();
}

void ChannelvaluePanel::drawPointerSector(QPainter *painter)
{
    float radius = 87.5f;
    painter->save();
    painter->setPen(Qt::NoPen);

    QRectF rect(-radius, -radius, radius * 2, radius * 2);
    painter->setBrush(QColor(50, 154, 255, 50));
    painter->drawPie(rect, -120*16, -value*16*10);

    painter->restore();
}

void ChannelvaluePanel::drawValue(QPainter *painter)
{
    int radius = 100;
    painter->save();
    QFont valueFont(QStringLiteral("Microsoft YaHei"), 22, QFont::Bold);
    painter->setFont(valueFont);

    QRectF textRect(-radius, -52, radius * 2, 56);
    QString strValue = QString("%1").arg((double)value, 0, 'f', 0);

    QPen outline(QColor(20, 50, 80, 180));
    outline.setWidthF(2.0);
    painter->setPen(outline);
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            painter->drawText(textRect.translated(dx, dy), Qt::AlignCenter, strValue);
        }
    }
    painter->setPen(QColor(255, 255, 255));
    painter->drawText(textRect, Qt::AlignCenter, strValue);

    painter->restore();
}

void ChannelvaluePanel::drawUnit(QPainter *painter)
{
    int radius = 100;
    painter->save();
    QFont labelFont(QStringLiteral("Microsoft YaHei"), 17, QFont::Bold);
    painter->setFont(labelFont);

    QRectF textRect(-radius, 4, radius * 2, 42);
    const QString reminder = QString::fromUtf8("通道 %1").arg(channelnumindex);

    painter->setPen(QColor(255, 255, 255));
    QFont outlineFont(QStringLiteral("Microsoft YaHei"), 17, QFont::Bold);
    painter->setFont(outlineFont);
    painter->setPen(QColor(20, 50, 80, 200));
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            painter->drawText(textRect.translated(dx, dy), Qt::AlignHCenter | Qt::AlignTop, reminder);
        }
    }
    painter->setPen(QColor(255, 248, 220));
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop, reminder);

    painter->restore();
}

double ChannelvaluePanel::getValue() const
{
    return this->value;
}

int ChannelvaluePanel::getHShearValue() const
{
    return this->hShearValue;
}

int ChannelvaluePanel::getVShearValue() const
{
    return this->vShearValue;
}

double ChannelvaluePanel::getRadiusInner() const
{
    return radiusInner;
}

double ChannelvaluePanel::getRadiusOuter() const
{
    return radiusOuter;
}

double ChannelvaluePanel::getRadiusHalo() const
{
    return radiusHalo;
}

QColor ChannelvaluePanel::getColorOuterFrame() const
{
    return colorOuterFrame;
}

QColor ChannelvaluePanel::getColorInnerStart() const
{
    return colorInnerStart;
}

QColor ChannelvaluePanel::getColorInnerEnd() const
{
    return colorInnerEnd;
}

QColor ChannelvaluePanel::getColorOuterStart() const
{
    return colorOuterStart;
}

QColor ChannelvaluePanel::getColorOuterEnd() const
{
    return colorOuterEnd;
}

QColor ChannelvaluePanel::getColorHaloStart() const
{
    return colorHaloStart;
}

QColor ChannelvaluePanel::getColorHaloEnd() const
{
    return colorHaloEnd;
}

void ChannelvaluePanel::setValue(int value)
{
    setValue(double(value));
}

void ChannelvaluePanel::setValue(double value) {
    updateValue(value);
}

void ChannelvaluePanel::setHShearValue(int value)
{
    if(value > 100 || value < -100)
        return;

    this->hShearValue = value;
    update();
}

void ChannelvaluePanel::setVShearValue(int value)
{
    if(value > 100 || value < -100)
        return;

    this->vShearValue = value;
    update();
}

void ChannelvaluePanel::setColorOuterFrame(QColor color)
{
    colorOuterFrame = color;
}

void ChannelvaluePanel::setRadiusInner(int radius)
{
    setRadiusInner(double(radius));
}

void ChannelvaluePanel::setRadiusInner(double radius)
{
    if(radius >= 0.0f && radius < 100.0f){
        radiusInner = radius;
        update();
    }
}

void ChannelvaluePanel::setRadiusOuter(int radius)
{
    setRadiusOuter(double(radius));
}

void ChannelvaluePanel::setRadiusOuter(double radius)
{
    if(radius > 0.0f && radius < 100.0f){
        radiusOuter = radius;
        update();
    }
}

void ChannelvaluePanel::setRadiusHalo(int radius)
{
    setRadiusHalo(double(radius));
}

void ChannelvaluePanel::setRadiusHalo(double radius)
{
    if(radius > 0.0f && radius < 100.0f){
        radiusHalo = radius;
        update();
    }
}

void ChannelvaluePanel::setColorInnerStart(QColor color)
{
    colorInnerStart = color;
}

void ChannelvaluePanel::setColorInnerEnd(QColor color)
{
    colorInnerEnd = color;
}

void ChannelvaluePanel::setColorOuterStart(QColor color)
{
    colorOuterStart = color;
}

void ChannelvaluePanel::setColorOuterEnd(QColor color)
{
    colorOuterEnd = color;
}

void ChannelvaluePanel::setColorHaloStart(QColor color)
{
    colorHaloStart = color;
}

void ChannelvaluePanel::setColorHaloEnd(QColor color)
{
    colorHaloEnd = color;
}

void ChannelvaluePanel::startShearAnimal(int duration, int hShearValue, int vShearValue)
{
    if(hShearValue == this->hShearValue && vShearValue == this->vShearValue){
        return;
    }

    if(hShearAnimation->state() != QPropertyAnimation::Stopped){
        hShearAnimation->stop();
    }

    if(vShearAnimation->state() != QPropertyAnimation::Stopped){
        vShearAnimation->stop();
    }

    hShearAnimation->setDuration(duration);
    hShearAnimation->setStartValue(this->hShearValue);
    hShearAnimation->setEndValue(hShearValue);
    hShearAnimation->start();

    vShearAnimation->setDuration(duration);
    vShearAnimation->setStartValue(this->vShearValue);
    vShearAnimation->setEndValue(vShearValue);
    vShearAnimation->start();
}

void ChannelvaluePanel::updateValue(double value)
{
    if(value > 4095.0 || value < 0.0){
        return;
    }

    this->value = value;
    //update();
    this->update();
   // emit valueChanged(value);
}

void ChannelvaluePanel::setChannelnum(quint8  index)
{
    channelnumindex = index;
}
