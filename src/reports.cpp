#include "reports.h"

#include <QAbstractTextDocumentLayout>
#include <QBuffer>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextTable>

#include <memory>
#include <vector>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoReports", text); }

void paragraph(QTextCursor &cursor, const QString &text, int size, bool bold,
               int before = 0, int after = 0)
{
    QTextBlockFormat block;
    block.setTopMargin(before);
    block.setBottomMargin(after);
    QTextCharFormat format;
    format.setFontPointSize(size);
    format.setForeground(QColor("#1b2935"));
    format.setFontWeight(bold ? QFont::Bold : QFont::Normal);
    cursor.insertBlock(block, format);
    cursor.insertText(text, format);
}

void table(QTextCursor &cursor, const QList<ReportField> &rows, const QString &left, const QString &right)
{
    if (rows.isEmpty())
        return;
    QTextTableFormat format;
    format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    format.setColumnWidthConstraints({QTextLength(QTextLength::PercentageLength, 34),
                                      QTextLength(QTextLength::PercentageLength, 66)});
    format.setCellPadding(5);
    format.setCellSpacing(0);
    format.setBorder(0.5);
    format.setBorderBrush(QColor("#d7e0e8"));
    format.setHeaderRowCount(1);
    auto *result = cursor.insertTable(int(rows.size()) + 1, 2, format);
    for (int column = 0; column < 2; ++column) {
        auto cell = result->cellAt(0, column);
        QTextCharFormat style = cell.format();
        style.setBackground(QColor("#e7edf3"));
        style.setFontWeight(QFont::Bold);
        cell.setFormat(style);
        cell.firstCursorPosition().insertText(column == 0 ? left : right, style);
    }
    for (qsizetype i = 0; i < rows.size(); ++i) {
        result->cellAt(int(i + 1), 0).firstCursorPosition().insertText(rows[i].label);
        result->cellAt(int(i + 1), 1).firstCursorPosition().insertText(rows[i].value);
    }
    cursor = result->lastCursorPosition();
    cursor.movePosition(QTextCursor::NextBlock);
}

void figure(QTextDocument &document, QTextCursor &cursor, const QImage &image, const QSize &limit,
            int &index, const QString &caption = {})
{
    if (image.isNull())
        return;
    QImage artwork = image;
    if (!caption.isEmpty()) {
        constexpr int captionHeight = 34;
        artwork = QImage(image.width(), image.height() + captionHeight, QImage::Format_RGB32);
        artwork.fill(Qt::white);
        QPainter painter(&artwork);
        QFont font;
        font.setPixelSize(18);
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(QColor("#1b2935"));
        const auto text = painter.fontMetrics().elidedText(caption, Qt::ElideRight, artwork.width() - 16);
        painter.drawText(QRect(8, 0, artwork.width() - 16, captionHeight), Qt::AlignCenter, text);
        painter.drawImage(QPoint(0, captionHeight), image);
    }
    QTextBlockFormat block;
    block.setAlignment(Qt::AlignHCenter);
    block.setTopMargin(caption.isEmpty() ? 0 : 10);
    block.setBottomMargin(8);
    cursor.insertBlock(block, QTextCharFormat{});
    const QUrl url(QStringLiteral("thermosuite:asset/%1").arg(++index));
    document.addResource(QTextDocument::ImageResource, url, artwork);
    QTextImageFormat format;
    const auto size = artwork.size().scaled(limit, Qt::KeepAspectRatio);
    format.setName(url.toString());
    format.setWidth(size.width());
    format.setHeight(size.height());
    cursor.insertImage(format);
}
}

ReportTemplate defaultReportTemplate()
{
    return {tr("Standard"), tr("Thermografiebericht"), {}, {}, {},
        {{tr("Datum"), {}}, {tr("Kunde"), {}}, {tr("Prüfobjekt"), {}}, {tr("Prüfer"), {}},
         {tr("Befund"), {}}, {tr("Empfehlung"), {}}}};
}

QByteArray encodeTemplate(const ReportTemplate &layout)
{
    QByteArray logo;
    QBuffer buffer(&logo);
    if (!layout.logo.isNull() &&
        (!buffer.open(QIODevice::WriteOnly) || !layout.logo.save(&buffer, "PNG")))
        throw Error(tr("Das Firmenlogo konnte nicht gespeichert werden."));
    QJsonArray fields;
    for (const auto &field : layout.fields)
        fields.append(QJsonObject{{"label", field.label}, {"default", field.value}});
    return QJsonDocument(QJsonObject{
        {"version", 1}, {"name", layout.name}, {"title", layout.title},
        {"header", layout.header}, {"footer", layout.footer}, {"logo", QString::fromLatin1(logo.toBase64())},
        {"fields", fields}
    }).toJson(QJsonDocument::Compact);
}

ReportTemplate decodeTemplate(QByteArrayView bytes)
{
    const auto object = QJsonDocument::fromJson(bytes.toByteArray()).object();
    if (object.value("version").toInt() != 1)
        throw Error(tr("Unbekanntes Format der Berichtsvorlage."));
    ReportTemplate result{object.value("name").toString(), object.value("title").toString(),
                          object.value("header").toString(), object.value("footer").toString(), {}, {}};
    const auto logo = object.value("logo").toString().toLatin1();
    if (!logo.isEmpty() && !result.logo.loadFromData(QByteArray::fromBase64(logo), "PNG"))
        throw Error(tr("Das gespeicherte Firmenlogo ist beschädigt."));
    for (const auto &item : object.value("fields").toArray()) {
        const auto field = item.toObject();
        const auto label = field.value("label").toString();
        if (!label.isEmpty())
            result.fields.append({label, field.value("default").toString()});
    }
    return result;
}

namespace {
class ReportPages {
public:
    explicit ReportPages(QSizeF body) : body_(body) {}

    using Document = std::unique_ptr<QTextDocument>;

    Document document() const
    {
        auto doc = std::make_unique<QTextDocument>();
        auto font = doc->defaultFont();
        font.setPointSizeF(10);
        doc->setDefaultFont(font);
        auto text = doc->defaultTextOption();
        text.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        doc->setDefaultTextOption(text);
        doc->setDocumentMargin(0);
        doc->setPageSize(body_);
        return doc;
    }

    void add(Document document) { sections.push_back(std::move(document)); }

    QSize size(qreal heightFraction) const
    {
        return QSize(int(body_.width()), int(body_.height() * heightFraction));
    }

    void text(const QString &title, const QString &value)
    {
        if (value.trimmed().isEmpty())
            return;
        auto doc = document();
        QTextCursor cursor(doc.get());
        paragraph(cursor, title, 18, true, 0, 12);
        // Ordinary text blocks allow Qt to paginate a long field at line boundaries.
        for (const auto &line : value.split(QLatin1Char('\n')))
            paragraph(cursor, line, 10, false, 0, 3);
        add(std::move(doc));
    }

    std::vector<Document> sections;

private:
    QSizeF body_;
};

void addCover(ReportPages &pages, const ReportData &report)
{
    const auto build = [&](const QList<ReportField> &fields) {
        auto doc = pages.document();
        QTextCursor cursor(doc.get());
        paragraph(cursor, report.title, 24, true, 0, 16);
        int index = 0;
        figure(*doc, cursor, report.cover, pages.size(0.58), index);
        cursor.insertBlock();
        table(cursor, fields, tr("Berichtsfeld"), tr("Angabe"));
        return doc;
    };
    QList<ReportField> coverFields;
    QList<ReportField> continuation;
    for (const auto &field : report.fields) {
        if (field.value.trimmed().isEmpty())
            continue;
        auto proposed = coverFields;
        proposed.append(field);
        if (build(proposed)->pageCount() == 1)
            coverFields.append(field);
        else
            continuation.append(field);
    }
    pages.add(build(coverFields));
    for (const auto &field : continuation)
        pages.text(tr("Berichtsfeld · %1").arg(field.label), field.value);
}

QImage reportPicture(const ReportImage &image)
{
    if (image.presentation.isNull() || image.reference.isNull())
        return image.presentation;

    const auto &thermal = image.presentation;
    const auto &reference = image.reference;
    const int gap = qMax(1, thermal.width() / 25);
    const int labelHeight = qMax(1, thermal.height() / 23);
    const auto thumbnail = reference.size().scaled(QSize(qMax(1, thermal.width() * 2 / 5),
                                                         qMax(1, thermal.height() / 3)),
                                                    Qt::KeepAspectRatio);
    const int x = thermal.width() + gap;
    QImage result(x + thumbnail.width(), thermal.height(), QImage::Format_RGB32);
    result.fill(Qt::white);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QPoint(), thermal);
    painter.drawImage(QRect(QPoint(x, labelHeight), thumbnail), reference);
    auto font = painter.font();
    font.setPixelSize(qMax(1, qMin(labelHeight * 3 / 4, thumbnail.width() / 6)));
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor("#1b2935"));
    painter.drawText(QRect(x, 0, thumbnail.width(), labelHeight),
                     Qt::AlignLeft | Qt::AlignVCenter, tr("Klarbild"));
    painter.end();
    return result;
}

void addImage(ReportPages &pages, const ReportImage &image, int number)
{
    const auto title = tr("Bild %1 · %2").arg(number).arg(image.name);
    const auto artwork = reportPicture(image);
    const auto tables = [&](QTextCursor &cursor) {
        table(cursor, image.measurements, tr("Messung / Markierung"), tr("Ergebnis"));
        table(cursor, image.metadata, tr("Kamera-Metadaten"), tr("Angabe"));
    };
    const auto build = [&](qreal fraction, bool withTables, bool withCaption, bool withText) {
        auto doc = pages.document();
        QTextCursor cursor(doc.get());
        paragraph(cursor, title, 17, true, 0, 9);
        if (withCaption && !image.caption.trimmed().isEmpty())
            paragraph(cursor, image.caption, 10, false, 0, 8);
        int index = 0;
        figure(*doc, cursor, artwork, pages.size(fraction), index);
        cursor.insertBlock();
        if (withTables)
            tables(cursor);
        if (withText && !image.freeText.trimmed().isEmpty()) {
            paragraph(cursor, tr("Bemerkung"), 11, true, 8, 4);
            paragraph(cursor, image.freeText, 10, false);
        }
        return doc;
    };

    qreal fraction = 0.58;
    while (fraction > 0.37 && build(fraction, true, false, false)->pageCount() > 1)
        fraction -= 0.05;
    const bool tablesFit = build(fraction, true, false, false)->pageCount() == 1;
    const bool captionFits = build(fraction, tablesFit, true, false)->pageCount() == 1;
    const bool textFits = build(fraction, tablesFit, captionFits, true)->pageCount() == 1;
    pages.add(build(fraction, tablesFit, captionFits, textFits));
    if (!captionFits)
        pages.text(tr("Bild %1 · Bildbeschreibung").arg(number), image.caption);
    if (!tablesFit) {
        auto doc = pages.document();
        QTextCursor cursor(doc.get());
        paragraph(cursor, tr("Bild %1 · Messwerte und Bilddaten").arg(number), 17, true, 0, 9);
        tables(cursor);
        pages.add(std::move(doc));
    }
    if (!textFits)
        pages.text(tr("Bild %1 · Bemerkung").arg(number), image.freeText);
    if (!image.diagrams.isEmpty()) {
        auto doc = pages.document();
        QTextCursor cursor(doc.get());
        paragraph(cursor, tr("Bild %1 · Diagramme").arg(number), 17, true, 0, 9);
        int index = 0;
        for (const auto &[name, chart] : image.diagrams)
            figure(*doc, cursor, chart, pages.size(0.38), index, name);
        pages.add(std::move(doc));
    }
}

void addConclusion(ReportPages &pages, const ReportData &report)
{
    if (report.findings.trimmed().isEmpty() && report.recommendation.trimmed().isEmpty())
        return;
    auto together = pages.document();
    QTextCursor cursor(together.get());
    paragraph(cursor, tr("Befund und Empfehlung"), 18, true, 0, 12);
    for (const auto &[title, value] : {ReportField{tr("Befund"), report.findings},
                                      ReportField{tr("Empfehlung"), report.recommendation}}) {
        if (value.trimmed().isEmpty())
            continue;
        paragraph(cursor, title, 12, true, 9, 5);
        paragraph(cursor, value, 10, false);
    }
    if (together->pageCount() == 1) {
        pages.add(std::move(together));
        return;
    }
    pages.text(tr("Befund"), report.findings);
    pages.text(tr("Empfehlung"), report.recommendation);
}
}

bool paintReport(QPagedPaintDevice &device, const ReportData &report)
{
    QPainter painter(&device);
    if (!painter.isActive())
        return false;
    // Work in logical CSS-style pixels so PDF and print preview share the same layout.
    painter.scale(device.logicalDpiX() / 96.0, device.logicalDpiY() / 96.0);
    const QSizeF page(device.width() * 96.0 / device.logicalDpiX(),
                      device.height() * 96.0 / device.logicalDpiY());
    constexpr int headerHeight = 86, footerHeight = 38;
    const QSizeF body(page.width(), page.height() - headerHeight - footerHeight);
    if (body.width() < 100 || body.height() < 160)
        return false;

    ReportPages layout(body);
    addCover(layout, report);
    for (qsizetype i = 0; i < report.images.size(); ++i)
        addImage(layout, report.images.at(i), int(i + 1));
    addConclusion(layout, report);

    int pages = 0;
    for (const auto &document : layout.sections)
        pages += document->pageCount();
    int i = 0;
    for (const auto &document : layout.sections) {
        for (int sectionPage = 0; sectionPage < document->pageCount(); ++sectionPage, ++i) {
        if (i && !device.newPage())
            return false;
        painter.setPen(QColor("#253746"));
        QFont font;
        font.setPixelSize(13);
        painter.setFont(font);
        qreal headerLeft = 0;
        if (!report.layout.logo.isNull()) {
            const auto size = report.layout.logo.size().scaled(QSize(174, 59), Qt::KeepAspectRatio);
            painter.drawImage(QRect(QPoint(0, 4), size), report.layout.logo);
            headerLeft = size.width() + 18;
        }
        painter.drawText(QRectF(headerLeft, 3, page.width() - headerLeft, headerHeight - 20),
                         Qt::AlignVCenter | Qt::TextWordWrap, report.layout.header);
        painter.setPen(QColor("#b7c7d5"));
        painter.drawLine(QPointF(0, headerHeight - 10), QPointF(page.width(), headerHeight - 10));
        painter.drawLine(QPointF(0, page.height() - footerHeight + 4),
                         QPointF(page.width(), page.height() - footerHeight + 4));
        painter.setPen(QColor("#253746"));
        painter.drawText(QRectF(0, page.height() - footerHeight + 9, page.width() - 92, footerHeight - 10),
                         Qt::AlignVCenter | Qt::TextWordWrap, report.layout.footer);
        painter.drawText(QRectF(page.width() - 92, page.height() - footerHeight + 9, 92, footerHeight - 10),
                         Qt::AlignVCenter | Qt::AlignRight, tr("%1 / %2").arg(i + 1).arg(pages));

        const QRectF slice(0, sectionPage * body.height(), body.width(), body.height());
        painter.save();
        painter.setClipRect(QRectF(0, headerHeight, body.width(), body.height()));
        painter.translate(0, headerHeight - slice.top());
        QAbstractTextDocumentLayout::PaintContext context;
        context.clip = slice;
        context.palette.setColor(QPalette::Text, QColor("#1b2935"));
        document->documentLayout()->draw(&painter, context);
        painter.restore();
        }
    }
    return painter.end();
}

QByteArray reportPdf(const ReportData &report)
{
    QByteArray bytes;
    QBuffer output(&bytes);
    output.open(QIODevice::WriteOnly);
    {
        QPdfWriter pdf(&output);
        pdf.setTitle(report.title);
        pdf.setCreator(QStringLiteral("ThermoSuite"));
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setResolution(144);
        pdf.setPageMargins(QMarginsF(15, 13, 15, 13), QPageLayout::Millimeter);
        if (!paintReport(pdf, report))
            throw Error(tr("Der Bericht konnte nicht als PDF erstellt werden."));
    }
    return bytes;
}
}
