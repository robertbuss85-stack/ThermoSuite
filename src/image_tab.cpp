#include "image_tab.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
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
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoImageTab", text); }
QString temp(double value) { return tr("%1 °C").arg(QLocale().toString(value, 'f', 2)); }
enum class ImageMode { Thermal, Original, Reference, Overlay, SideBySide };

class ReferencePreview final : public QLabel {
public:
    explicit ReferencePreview(QWidget *parent) : QLabel(parent)
    {
        setCursor(Qt::OpenHandCursor);
    }

    std::function<void(QPointF)> pan;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        const auto size = pixmap().deviceIndependentSize();
        const auto center = QRectF(contentsRect()).center();
        if (event->button() != Qt::LeftButton ||
            !QRectF(center - QPointF(size.width(), size.height()) / 2, size).contains(event->position())) {
            QLabel::mousePressEvent(event);
            return;
        }
        previous_ = event->position();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!previous_ || !pan) {
            QLabel::mouseMoveEvent(event);
            return;
        }
        const auto delta = event->position() - *previous_;
        previous_ = event->position();
        const auto size = pixmap().deviceIndependentSize();
        if (!size.isEmpty())
            pan({delta.x() / size.width(), delta.y() / size.height()});
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && previous_) {
            previous_.reset();
            setCursor(Qt::OpenHandCursor);
            event->accept();
        } else {
            QLabel::mouseReleaseEvent(event);
        }
    }

private:
    std::optional<QPointF> previous_;
};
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
        if (!tab_.showsThermal())
            return;
        painter->save();
        painter->setClipRect(tab_.thermalRect());
        const auto zoom = qMax(0.05, qAbs(painter->worldTransform().m11()));
        paintMarks(*painter, tab_.thermalRect(), tab_.data.frame.size(), tab_.edits, tab_.results,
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
        painter->restore();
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
        if (!tab_.showsThermal() || !tab_.thermalRect().contains(mapped))
            return {-1, -1};
        return {int(std::floor(mapped.x())), int(std::floor(mapped.y()))};
    }

    ImageTab &tab_;
    QPointF previous_;
    bool panning_ = false;
};

ImageTab::ImageTab(ArchivedImage image, ImageEdits currentEdits, QWidget *parent)
    : QWidget(parent), data(std::move(image)), edits(std::move(currentEdits)),
      results(evaluateMarks(data.frame, edits)), scene_(new QGraphicsScene(this)), view_(new ThermalView(*this)),
      base_(scene_->addPixmap({})), referenceItem_(scene_->addPixmap({})),
      lower_(new QDoubleSpinBox(this)), upper_(new QDoubleSpinBox(this)),
      mode_(new QComboBox(this)), palettes_(new QComboBox(this)), limits_(new QComboBox(this)),
      tools_(new QComboBox(this)), hint_(new QLabel(this)), opacity_(new QSlider(Qt::Horizontal, this))
{
    QImageReader reader(data.original, "jpeg");
    original_ = reader.read();
    if (original_.isNull())
        throw Error(tr("Das archivierte JPEG konnte nicht gelesen werden."));
    mode_->setObjectName(QStringLiteral("imageMode"));
    mode_->addItem(tr("Radiometrisch"), int(ImageMode::Thermal));
    mode_->addItem(tr("Original-JPEG"), int(ImageMode::Original));
    reference_ = referencePhoto(data, original_);
    if (!reference_.image.isNull()) {
        referenceItem_->setPixmap(QPixmap::fromImage(reference_.image));
        referenceItem_->setTransformationMode(Qt::SmoothTransformation);
        referenceItem_->setZValue(1);
        mode_->addItem(tr("Klarbild"), int(ImageMode::Reference));
        mode_->addItem(tr("Überlagert"), int(ImageMode::Overlay));
        mode_->addItem(tr("Nebeneinander"), int(ImageMode::SideBySide));
    }
    opacity_->setRange(0, 100);
    opacity_->setValue(60);
    opacity_->setMaximumWidth(100);
    opacity_->setAccessibleName(tr("Deckkraft des Klarbilds"));
    opacity_->setToolTip(tr("Deckkraft des Klarbilds über dem Wärmebild"));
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
    auto *opacityLabel = new QLabel(tr("Klarbild-Deckkraft"), this);
    toolsRow->addWidget(opacityLabel);
    toolsRow->addWidget(opacity_);
    auto *crop = new QPushButton(tr("Klarbild zuschneiden…"), this);
    crop->setObjectName(QStringLiteral("cropReference"));
    crop->setVisible(!reference_.image.isNull());
    toolsRow->addWidget(crop);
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
    for (auto *combo : {palettes_, limits_})
        connect(combo, &QComboBox::currentIndexChanged, this, update);
    connect(mode_, &QComboBox::currentIndexChanged, this, [this, opacityLabel] {
        cancel();
        opacityLabel->setVisible(static_cast<ImageMode>(mode_->currentData().toInt()) == ImageMode::Overlay);
        refreshImage();
        fitImage();
    });
    connect(opacity_, &QSlider::valueChanged, this, [this](int value) { referenceItem_->setOpacity(value / 100.0); });
    for (auto *spin : {lower_, upper_})
        connect(spin, &QDoubleSpinBox::valueChanged, this, update);
    connect(fit, &QPushButton::clicked, this, [this] { fitImage(); });
    connect(crop, &QPushButton::clicked, this, [this] { editReferenceCrop(); });
    connect(tools_, &QComboBox::currentIndexChanged, this, [this] { cancel(); });
    setHint();
    opacityLabel->hide();
    refreshImage();
}

QRectF ImageTab::thermalRect() const { return QRectF(QPointF(), QSizeF(data.frame.size())); }
bool ImageTab::showsThermal() const
{
    return static_cast<ImageMode>(mode_->currentData().toInt()) != ImageMode::Reference;
}

void ImageTab::editReferenceCrop()
{
    const auto &photo = reference_.image;
    const auto size = data.frame.size();
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Klarbild am Wärmebild ausrichten"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *instruction = new QLabel(tr("Ziehe das Klarbild rechts mit gedrückter linker Maustaste. Nutze Zoom und Überlagerung, um markante Punkte auszurichten."), &dialog);
    instruction->setWordWrap(true);
    layout->addWidget(instruction);

    auto *images = new QHBoxLayout;
    auto *thermal = new QLabel(&dialog);
    auto *visible = new ReferencePreview(&dialog);
    for (auto *image : {thermal, static_cast<QLabel *>(visible)}) {
        image->setAlignment(Qt::AlignCenter);
        images->addWidget(image, 1);
    }
    thermal->setAccessibleName(tr("Wärmebild"));
    visible->setAccessibleName(tr("Zugeschnittenes Klarbild"));
    visible->setObjectName(QStringLiteral("referenceCropPreview"));
    const auto preview = size.scaled(QSize(270, 320), Qt::KeepAspectRatio);
    const auto range = scale();
    const auto thermalPreview = renderThermal(data.frame, palette(),
        range.minimum < range.maximum ? range : automaticScale(data.frame)).scaled(preview);
    thermal->setPixmap(QPixmap::fromImage(thermalPreview));
    layout->addLayout(images);
    auto *blend = new QCheckBox(tr("Wärmebild über Klarbild einblenden"), &dialog);
    blend->setObjectName(QStringLiteral("referenceCropBlend"));
    layout->addWidget(blend);

    auto *form = new QFormLayout;
    const auto slider = [&](const QString &title, int min, int max, int value) {
        auto *control = new QSlider(Qt::Horizontal, &dialog);
        control->setRange(min, max);
        control->setValue(value);
        control->setAccessibleName(title);
        form->addRow(title, control);
        return control;
    };
    const auto baseCrop = referenceCropRect(photo.size(), size);
    const auto current = edits.referenceCrop.value_or(baseCrop);
    const auto fraction = [](qreal start, qreal extent, qreal fallback) {
        return extent < 0.99999 ? qBound(0.0, start / (1 - extent), 1.0) : fallback;
    };
    QPointF position(fraction(current.x(), current.width(), 0.5), fraction(current.y(), current.height(), 0.5));
    auto *zoom = slider(tr("Zoom"), 100, 350, qRound(100 * baseCrop.width() / current.width()));
    auto *horizontal = slider(tr("Horizontal"), 0, 100, qRound(position.x() * 100));
    auto *vertical = slider(tr("Vertikal"), 0, 100, qRound(position.y() * 100));
    const auto positionHint = tr("Ist in dieser Richtung kein Rand frei, wird beim Verschieben leicht hineingezoomt.");
    horizontal->setToolTip(positionHint);
    vertical->setToolTip(positionHint);
    layout->addLayout(form);
    const auto crop = [&] {
        return referenceCropRect(photo.size(), size, zoom->value() / 100.0, position);
    };
    const auto update = [&] {
        auto rendered = cropReferencePhoto(photo, size, crop()).scaled(preview, Qt::IgnoreAspectRatio,
                                                                       Qt::SmoothTransformation);
        if (blend->isChecked()) {
            QPainter painter(&rendered);
            painter.setOpacity(0.5);
            painter.drawImage(QPoint(), thermalPreview);
        }
        visible->setPixmap(QPixmap::fromImage(rendered));
    };
    connect(zoom, &QSlider::valueChanged, &dialog, update);
    connect(blend, &QCheckBox::toggled, &dialog, update);
    for (auto *control : {horizontal, vertical}) {
        connect(control, &QSlider::valueChanged, &dialog, [&, control] {
            const bool isVertical = control == vertical;
            (isVertical ? position.ry() : position.rx()) = control->value() / 100.0;
            const auto rect = crop();
            const auto extent = isVertical ? rect.height() : rect.width();
            if (extent >= 0.99999)
                zoom->setValue(115);
            else
                update();
        });
    }
    visible->pan = [&](QPointF drag) {
        if (drag.isNull())
            return;
        const QSignalBlocker blockX(horizontal), blockY(vertical), blockZoom(zoom);
        auto rect = crop();
        if ((drag.x() != 0 && rect.width() >= 0.99999) ||
            (drag.y() != 0 && rect.height() >= 0.99999)) {
            zoom->setValue(115);
            rect = crop();
        }
        position.setX(fraction(rect.x() - drag.x() * rect.width(), rect.width(), position.x()));
        position.setY(fraction(rect.y() - drag.y() * rect.height(), rect.height(), position.y()));
        horizontal->setValue(qRound(position.x() * 100));
        vertical->setValue(qRound(position.y() * 100));
        update();
    };
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel |
                                         QDialogButtonBox::RestoreDefaults, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText(tr("Zuschnitt speichern"));
    buttons->button(QDialogButtonBox::RestoreDefaults)->setText(tr("Mittig zurücksetzen"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &dialog, [&] {
        const QSignalBlocker blockX(horizontal), blockY(vertical), blockZoom(zoom);
        position = {0.5, 0.5};
        horizontal->setValue(50);
        vertical->setValue(50);
        zoom->setValue(100);
        update();
    });
    layout->addWidget(buttons);
    update();
    if (dialog.exec() == QDialog::Accepted && commit) {
        auto updated = edits;
        updated.referenceCrop = crop();
        commit(updated);
        mode_->setCurrentIndex(mode_->findData(int(ImageMode::SideBySide)));
    }
}

void ImageTab::fitImage() { view_->fitInView(scene_->sceneRect(), Qt::KeepAspectRatio); }
Palette ImageTab::palette() const { return static_cast<Palette>(palettes_->currentData().toInt()); }

Scale ImageTab::scale() const
{
    return limits_->currentIndex() == 0 ? automaticScale(data.frame) : Scale{lower_->value(), upper_->value()};
}

void ImageTab::refreshImage()
{
    const auto mode = static_cast<ImageMode>(mode_->currentData().toInt());
    const bool thermal = showsThermal();
    const bool renderPalette = thermal && mode != ImageMode::Original;
    const bool manual = renderPalette && limits_->currentIndex() == 1;
    palettes_->setEnabled(renderPalette);
    limits_->setEnabled(renderPalette);
    tools_->setEnabled(thermal);
    lower_->setEnabled(manual);
    upper_->setEnabled(manual);
    const auto range = scale();
    const bool valid = range.minimum < range.maximum;
    const auto message = valid ? QString{} : tr("Die Untergrenze muss kleiner als die Obergrenze sein.");
    lower_->setToolTip(message);
    upper_->setToolTip(message);
    const auto dimensions = thermalRect();
    base_->setVisible(thermal);
    if (thermal) {
        const auto image = mode == ImageMode::Original ? original_ :
            renderThermal(data.frame, palette(), valid ? range : automaticScale(data.frame), edits.isotherm);
        base_->setPixmap(QPixmap::fromImage(image));
        base_->setTransform(QTransform::fromScale(dimensions.width() / image.width(),
                                                  dimensions.height() / image.height()));
    }
    const bool overlay = mode == ImageMode::Overlay;
    const bool side = mode == ImageMode::SideBySide;
    opacity_->setVisible(overlay);
    referenceItem_->setVisible(overlay || side || !thermal);
    auto bounds = dimensions;
    if (referenceItem_->isVisible()) {
        const bool originalInset = overlay && !edits.referenceCrop;
        const auto photo = originalInset ? reference_.image :
            cropReferencePhoto(reference_.image, data.frame.size(), edits.referenceCrop);
        referenceItem_->setPixmap(QPixmap::fromImage(photo));
        const auto &inset = reference_.relativePosition;
        const auto photoSize = QSizeF(photo.size()).scaled(dimensions.size(), Qt::KeepAspectRatio);
        const QRectF target = overlay ? (originalInset ?
            QRectF(inset.x() * dimensions.width(), inset.y() * dimensions.height(),
                   inset.width() * dimensions.width(), inset.height() * dimensions.height()) : dimensions)
            : QRectF(QPointF(side ? dimensions.right() + 12 : 0, (dimensions.height() - photoSize.height()) / 2),
                     photoSize);
        referenceItem_->setTransform(QTransform::fromScale(target.width() / photo.width(),
                                                           target.height() / photo.height()));
        referenceItem_->setPos(target.topLeft());
        referenceItem_->setOpacity(overlay ? opacity_->value() / 100.0 : 1.0);
        bounds = thermal ? dimensions.united(target) : target;
    }
    scene_->setSceneRect(bounds);
    view_->viewport()->update();
}

void ImageTab::setEdits(ImageEdits updated)
{
    const bool refresh = edits.isotherm != updated.isotherm || edits.referenceCrop != updated.referenceCrop;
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
    if (!showsThermal()) {
        hint_->setText(tr("Klarbild · Temperaturwerte im Wärmebild messen."));
    } else if (placement_ == Placement::Caption) {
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
