#include "decoder.h"
#include <QCoreApplication>
#include <QTextStream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() != 2) {
        QTextStream(stderr) << "ThermoCLI <datei.jpg>\n";
        return 2;
    }
    try {
        const auto decoded = thermo::decodeImage(thermo::readBytes(app.arguments().at(1)));
        const auto stats = decoded.frame.statistics();
        QTextStream out(stdout);
        out.setRealNumberNotation(QTextStream::FixedNotation);
        out.setRealNumberPrecision(4);
        out << decoded.frame.size().width() << 'x' << decoded.frame.size().height()
            << " | min " << stats.minimum << " | max " << stats.maximum
            << " | mean " << stats.mean << " C\n";
    } catch (const thermo::Error &error) {
        QTextStream(stderr) << error.message << '\n';
        return 1;
    }
}
