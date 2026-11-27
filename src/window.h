#pragma once
#include "archive.h"
#include "reports.h"
#include <QMainWindow>

class QDockWidget;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QTabWidget;
class QTreeWidget;

namespace thermo {
class ImageTab;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QString root, QWidget *parent = nullptr);
    void importPaths(const QStringList &paths);
    void exportCurrent(const QString &path, bool pdf) const;

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    QDockWidget *dock(const QString &title, const QString &name, QWidget *widget,
                      Qt::DockWidgetArea area);
    ImageTab *activeImage() const;
    qint64 selectedProject() const;
    void refreshArchive(qint64 project);
    void filterArchive();
    void browseArchive(int direction);
    void refreshDetails();
    void openImage(qint64 id);
    void applyEdit(ImageTab *tab, const ImageEdits &updated);
    void restoreEdit(bool undo);
    void removeMark();
    void editNote();
    void configureIsotherm();
    void showChart(bool profile);
    void createReport();
    void assessImage();
    void showReportArchive();
    ReportImage reportImage(const ArchivedImage &image, const ImageEdits &edits,
                            Palette palette, Scale scale, const QString &caption,
                            const QStringList &metadata, bool diagrams) const;
    void newProject();
    void saveExport();
    void showLicenses();
    void showError(const QString &message);

    Archive archive_;
    QTabWidget *tabs_;
    QTreeWidget *tree_;
    QLineEdit *archiveSearch_;
    QPlainTextEdit *metadata_;
    QListWidget *points_;
    QLabel *cursor_;
    QMenu *viewMenu_;
};
}
