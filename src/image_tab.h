#pragma once

#include "archive.h"
#include "rendering.h"

#include <QWidget>
#include <functional>

class QComboBox;
class QDoubleSpinBox;
class QGraphicsPixmapItem;
class QGraphicsScene;
class QGraphicsView;
class QLabel;
class QSlider;

namespace thermo {
class ThermalView;

class ImageTab final : public QWidget {
public:
    ImageTab(ArchivedImage image, ImageEdits edits, QWidget *parent);
    void fitImage();
    Palette palette() const;
    Scale scale() const;
    void refreshImage();
    void setEdits(ImageEdits updated);
    void setSelected(int index);
    void beginMove(bool labelOnly);
    void chooseTool(MarkType type);

    ArchivedImage data;
    ImageEdits edits;
    QList<MarkResult> results;
    QList<ImageEdits> undo;
    QList<ImageEdits> redo;
    int selected = -1;

    std::function<void(QPoint)> hover;
    std::function<void(ImageEdits)> commit;
    std::function<void(QString)> status;

private:
    friend class ThermalView;
    void press(QPoint position);
    void drag(QPoint position);
    void release(QPoint position);
    void finishPath();
    void cancel();
    void submit(Mark mark);
    void placeExisting(QPoint position);
    bool multiClick() const;
    void setHint();
    void editReferenceCrop();
    QRectF thermalRect() const;
    bool showsThermal() const;

    QGraphicsScene *scene_;
    ThermalView *view_;
    QGraphicsPixmapItem *base_;
    QGraphicsPixmapItem *referenceItem_;
    QImage original_;
    ReferencePhoto reference_;
    QDoubleSpinBox *lower_;
    QDoubleSpinBox *upper_;
    QComboBox *mode_;
    QComboBox *palettes_;
    QComboBox *limits_;
    QComboBox *tools_;
    QLabel *hint_;
    QSlider *opacity_;
    QList<QPoint> drawing_;
    std::optional<QPoint> tip_;
    enum class Placement { Draw, Geometry, Caption };
    Placement placement_ = Placement::Draw;
};
}
