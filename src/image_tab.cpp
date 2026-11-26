#include "image_tab.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QPushButton>
#include <QScrollBar>
#include <QVBoxLayout>

#include <cmath>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoImageTab", text); }
QString temp(double value) { return tr("%1 °C").arg(QLocale().toString(value, 'f', 2)); }
}

class ThermalView final : public QGraphicsView {
public:
    explicit ThermalView(ImageTab &tab) : QGraphicsView(&tab), tab_(tab)
    {
        setMouseTracking(true);
        setBackgroundBrush(QColor("#141b24"));
        setTransformationAnchor(AnchorUnderMouse);
        setFrameShape(QFrame::NoFrame);
        setFocusPolicy(Qt::StrongFocus);
        setObjectName(QStringLiteral("thermalView"));
    }

protected:
    void drawForeground(QPainter *painter, const QRectF &) override
    {
        const auto zoom = qMax(0.05, qAbs(painter->worldTransform().m11()));
        paintMarks(*painter, sceneRect(), tab_.data.frame.size(), tab_.edits, tab_.results,
                   14.0 / zoom, tab_.selected);
        if (!tab_.drawing_.isEmpty()) {
            QPolygonF path;
            for (const auto vertex : tab_.drawing_)
                path.append(QPointF(vertex) + QPointF(0.5, 0.5));
            if (tab_.tip_)
                path.append(QPointF(*tab_.tip_) + QPointF(0.5, 0.5));
            QPen preview(QColor("#57e3fd"), 1, Qt::DashLine);
            preview.setCosmetic(true);
            painter->setPen(preview);
            painter->setBrush(Qt::NoBrush);
            const auto type = static_cast<MarkType>(tab_.tools_->currentData().toInt());
            if (!path.isEmpty() && (type == MarkType::Rectangle || type == MarkType::HotArea || type == MarkType::ColdArea))
                painter->drawRect(QRectF(path.first(), path.last()).normalized());
            else if (!path.isEmpty() && type == MarkType::Ellipse)
                painter->drawEllipse(QRectF(path.first(), path.last()).normalized());
            else if (type == MarkType::Polygon && path.size() > 2)
                painter->drawPolygon(path);
            else
                painter->drawPolyline(path);
        }
    }

    void wheelEvent(QWheelEvent *event) override
    {
        if (!event->angleDelta().y())
            return;
        const auto factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
        const auto resulting = transform().m11() * factor;
        if (resulting >= 0.1 && resulting <= 120.0)
            scale(factor, factor);
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (panning_) {
            const auto delta = event->position() - previous_;
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() - qRound(delta.x()));
            verticalScrollBar()->setValue(verticalScrollBar()->value() - qRound(delta.y()));
            previous_ = event->position();
        } else {
            tab_.drag(pixel(event));
        }
        if (tab_.hover)
            tab_.hover(pixel(event));
        QGraphicsView::mouseMoveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::MiddleButton || event->button() == Qt::RightButton) {
            panning_ = true;
            previous_ = event->position();
            viewport()->setCursor(Qt::ClosedHandCursor);
            event->accept();
        } else if (event->button() == Qt::LeftButton) {
            setFocus(Qt::MouseFocusReason);
            tab_.press(pixel(event));
            event->accept();
        } else {
            QGraphicsView::mousePressEvent(event);
        }
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (panning_ && (event->button() == Qt::MiddleButton || event->button() == Qt::RightButton)) {
            panning_ = false;
            viewport()->unsetCursor();
            event->accept();
        } else if (event->button() == Qt::LeftButton) {
            tab_.release(pixel(event));
            event->accept();
        } else {
            QGraphicsView::mouseReleaseEvent(event);
        }
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && tab_.multiClick()) {
            tab_.press(pixel(event));
            tab_.finishPath();
            event->accept();
        } else {
            QGraphicsView::mouseDoubleClickEvent(event);
        }
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            if (tab_.multiClick())
                tab_.finishPath();
            event->accept();
        } else if (event->key() == Qt::Key_Escape) {
            tab_.cancel();
            event->accept();
        } else {
            QGraphicsView::keyPressEvent(event);
        }
    }

    void leaveEvent(QEvent *event) override
    {
        if (tab_.hover)
            tab_.hover(QPoint(-1, -1));
        QGraphicsView::leaveEvent(event);
    }

private:
    QPoint pixel(const QMouseEvent *event) const
    {
        const auto mapped = mapToScene(event->position().toPoint());
        return {int(std::floor(mapped.x())), int(std::floor(mapped.y()))};
    }

    ImageTab &tab_;
    QPointF previous_;
    bool panning_ = false;
};

ImageTab::ImageTab(ArchivedImage image, ImageEdits currentEdits, QWidget *parent)
    : QWidget(parent), data(std::move(image)), edits(std::move(currentEdits)),
      results(evaluateMarks(data.frame, edits)), scene_(new QGraphicsScene(this)), view_(new ThermalView(*this)),
      base_(scene_->addPixmap({})), lower_(new QDoubleSpinBox(this)), upper_(new QDoubleSpinBox(this)),
      mode_(new QComboBox(this)), palettes_(new QComboBox(this)), limits_(new QComboBox(this)),
      tools_(new QComboBox(this)), hint_(new QLabel(this))
{
    QImageReader reader(data.original, "jpeg");
    original_ = reader.read();
    if (original_.isNull())
        throw Error(tr("Das archivierte JPEG konnte nicht gelesen werden."));
    mode_->addItems({tr("Radiometrisch"), tr("Original-JPEG")});
    for (const auto item : thermo::palettes())
        palettes_->addItem(paletteName(item), int(item));
    palettes_->setObjectName(QStringLiteral("thermalPalettes"));
    limits_->addItems({tr("Auto"), tr("Manuell")});
    const auto initial = automaticScale(data.frame);
    for (auto *spin : {lower_, upper_}) {
        spin->setRange(-273.15, 751.0);
        spin->setDecimals(2);
        spin->setSuffix(QStringLiteral(" °C"));
        spin->setKeyboardTracking(false);
    }
    lower_->setValue(initial.minimum);
    upper_->setValue(initial.maximum);
    lower_->setAccessibleName(tr("Untere Temperaturgrenze"));
    upper_->setAccessibleName(tr("Obere Temperaturgrenze"));
    mode_->setAccessibleName(tr("Bildmodus"));
    palettes_->setAccessibleName(tr("Farbpalette"));
    limits_->setAccessibleName(tr("Temperaturskala"));
    tools_->setAccessibleName(tr("Messwerkzeug"));
    tools_->setObjectName(QStringLiteral("markTools"));
    for (const auto type : {MarkType::Spot, MarkType::Line, MarkType::Polyline,
             MarkType::Rectangle, MarkType::Ellipse, MarkType::Polygon, MarkType::HotArea,
             MarkType::ColdArea, MarkType::Delta, MarkType::Arrow, MarkType::Freehand, MarkType::Note})
        tools_->addItem(markName(type), int(type));

    auto *fit = new QPushButton(tr("Einpassen"), this);
    auto *controls = new QHBoxLayout;
    controls->addWidget(mode_);
    controls->addWidget(palettes_);
    controls->addWidget(new QLabel(tr("Skala"), this));
    controls->addWidget(limits_);
    controls->addWidget(lower_);
    controls->addWidget(upper_);
    controls->addStretch();
    controls->addWidget(fit);
    auto *toolsRow = new QHBoxLayout;
    toolsRow->addWidget(tools_);
    toolsRow->addWidget(hint_, 1);
    hint_->setWordWrap(true);
    hint_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addLayout(controls);
    layout->addLayout(toolsRow);
    layout->addWidget(view_, 1);
    const auto stats = data.frame.statistics();
    const auto size = data.frame.size();
    layout->addWidget(new QLabel(tr("%1 × %2 Sensorpixel    Min %3    Max %4    Mittel %5")
        .arg(size.width()).arg(size.height())
        .arg(temp(stats.minimum), temp(stats.maximum), temp(stats.mean)), this));

    view_->setScene(scene_);
    scene_->setSceneRect(QRectF(QPointF(), QSizeF(size)));
    const auto update = [this] { refreshImage(); };
    for (auto *combo : {mode_, palettes_, limits_})
        connect(combo, &QComboBox::currentIndexChanged, this, update);
    for (auto *spin : {lower_, upper_})
        connect(spin, &QDoubleSpinBox::valueChanged, this, update);
    connect(fit, &QPushButton::clicked, this, [this] { fitImage(); });
    connect(tools_, &QComboBox::currentIndexChanged, this, [this] { cancel(); });
    setHint();
    refreshImage();
}

void ImageTab::fitImage() { view_->fitInView(scene_->sceneRect(), Qt::KeepAspectRatio); }
Palette ImageTab::palette() const { return static_cast<Palette>(palettes_->currentData().toInt()); }

Scale ImageTab::scale() const
{
    return limits_->currentIndex() == 0 ? automaticScale(data.frame) : Scale{lower_->value(), upper_->value()};
}

void ImageTab::refreshImage()
{
    const bool manual = limits_->currentIndex() == 1;
    lower_->setEnabled(manual);
    upper_->setEnabled(manual);
    const auto range = scale();
    const bool valid = range.minimum < range.maximum;
    const auto message = valid ? QString{} : tr("Die Untergrenze muss kleiner als die Obergrenze sein.");
    lower_->setToolTip(message);
    upper_->setToolTip(message);
    const auto image = mode_->currentIndex() == 1 ? original_ :
        renderThermal(data.frame, palette(), valid ? range : automaticScale(data.frame), edits.isotherm);
    base_->setPixmap(QPixmap::fromImage(image));
    const auto dimensions = data.frame.size();
    base_->setTransform(QTransform::fromScale(double(dimensions.width()) / image.width(),
                                              double(dimensions.height()) / image.height()));
    view_->viewport()->update();
}

void ImageTab::setEdits(ImageEdits updated)
{
    const bool refresh = edits.isotherm != updated.isotherm;
    edits = std::move(updated);
    results = evaluateMarks(data.frame, edits);
    if (selected >= edits.marks.size())
        selected = -1;
    if (refresh)
        refreshImage();
    else
        view_->viewport()->update();
}

void ImageTab::setSelected(int index)
{
    selected = index;
    view_->viewport()->update();
}

void ImageTab::chooseTool(MarkType type)
{
    cancel();
    if (type == MarkType::Hot || type == MarkType::Cold) {
        submit(Mark{type, {}, {}, {}});
        return;
    }
    const auto index = tools_->findData(int(type));
    if (index >= 0)
        tools_->setCurrentIndex(index);
    view_->setFocus();
}

void ImageTab::beginMove(bool labelOnly)
{
    if (selected < 0 || selected >= edits.marks.size())
        return;
    cancel();
    placement_ = labelOnly ? Placement::Caption : Placement::Geometry;
    setHint();
    view_->setFocus();
}

void ImageTab::setHint()
{
    if (placement_ == Placement::Caption) {
        hint_->setText(tr("Neue Position der Beschriftung anklicken. Esc bricht ab."));
    } else if (placement_ == Placement::Geometry) {
        hint_->setText(tr("Neuen Startpunkt anklicken. Esc bricht ab."));
    } else if (multiClick()) {
        hint_->setText(tr("Eckpunkte anklicken. Doppelklick oder Enter schließt ab."));
    } else {
        const auto type = static_cast<MarkType>(tools_->currentData().toInt());
        hint_->setText(type == MarkType::Spot || type == MarkType::Note ?
            tr("Position im Wärmebild anklicken.") : type == MarkType::Delta ?
            tr("Von Punkt A nach Punkt B ziehen. Das Ergebnis ist A − B.") :
            tr("Mit gedrückter linker Maustaste im Bild ziehen."));
    }
}

bool ImageTab::multiClick() const
{
    const auto type = static_cast<MarkType>(tools_->currentData().toInt());
    return type == MarkType::Polygon || type == MarkType::Polyline;
}

void ImageTab::press(QPoint position)
{
    if (!data.frame.at(position))
        return;
    if (placement_ != Placement::Draw) {
        placeExisting(position);
        return;
    }
    const auto type = static_cast<MarkType>(tools_->currentData().toInt());
    if (type == MarkType::Spot) {
        submit(Mark{type, {position}, {}, {}});
    } else if (type == MarkType::Note) {
        bool ok = false;
        const auto text = QInputDialog::getMultiLineText(this, tr("Textnotiz"), tr("Notiz"), {}, &ok).trimmed();
        if (ok && !text.isEmpty())
            submit(Mark{type, {position}, text, {}});
    } else if (multiClick()) {
        if (drawing_.size() < 256 && (drawing_.isEmpty() || drawing_.last() != position))
            drawing_.append(position);
    } else {
        drawing_ = {position};
    }
    tip_ = position;
    view_->viewport()->update();
}

void ImageTab::drag(QPoint position)
{
    if (drawing_.isEmpty() || !data.frame.at(position))
        return;
    if (static_cast<MarkType>(tools_->currentData().toInt()) == MarkType::Freehand &&
        drawing_.last() != position && drawing_.size() < 4095)
        drawing_.append(position);
    tip_ = position;
    view_->viewport()->update();
}

void ImageTab::release(QPoint position)
{
    if (drawing_.isEmpty() || multiClick())
        return;
    const auto type = static_cast<MarkType>(tools_->currentData().toInt());
    const QPoint end = data.frame.at(position) ? position : tip_.value_or(drawing_.first());
    if (drawing_.last() != end)
        drawing_.append(end);
    const auto vertices = drawing_;
    cancel();
    if (vertices.size() >= 2)
        submit(Mark{type, vertices, {}, {}});
}

void ImageTab::finishPath()
{
    if (!multiClick() || drawing_.isEmpty())
        return;
    const auto type = static_cast<MarkType>(tools_->currentData().toInt());
    if (drawing_.size() < (type == MarkType::Polygon ? 3 : 2)) {
        if (status)
            status(tr("Zu wenige Eckpunkte. Weitere Punkte setzen oder Esc drücken."));
        return;
    }
    const auto vertices = drawing_;
    cancel();
    submit(Mark{type, vertices, {}, {}});
}

void ImageTab::cancel()
{
    drawing_.clear();
    tip_.reset();
    placement_ = Placement::Draw;
    setHint();
    view_->viewport()->update();
}

void ImageTab::submit(Mark mark)
{
    if (!validMark(mark, data.frame)) {
        if (status)
            status(tr("Diese Markierung ist ungültig oder zu lang."));
        return;
    }
    if (edits.marks.contains(mark) || !commit)
        return;
    auto updated = edits;
    updated.marks.append(std::move(mark));
    selected = int(updated.marks.size()) - 1;
    commit(updated);
}

void ImageTab::placeExisting(QPoint position)
{
    if (selected < 0 || selected >= edits.marks.size())
        return cancel();
    auto updated = edits;
    auto &mark = updated.marks[selected];
    if (placement_ == Placement::Caption) {
        mark.label = position;
    } else if (!mark.vertices.isEmpty()) {
        const QPoint delta = position - mark.vertices.first();
        for (auto &vertex : mark.vertices)
            vertex += delta;
        if (mark.label)
            *mark.label += delta;
    } else {
        if (status)
            status(tr("Bildweite Extremwerte können nicht verschoben werden."));
        return cancel();
    }
    if (!validMark(mark, data.frame)) {
        if (status)
            status(tr("Die Markierung würde außerhalb des Bildes liegen."));
        return;
    }
    cancel();
    if (commit)
        commit(updated);
}
}
