// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <KCrash>
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>

#include <KIconTheme>
#include <KLocalizedString>
#include <KStyleManager>
#include <QTimer>
#include <QMessageLogger>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QTabletEvent>

#include <memory>

#include "config-drawy.hpp"
#include "context/aboutdata.hpp"
#include "drawycommandlineparser.hpp"
#include "window/window.hpp"
#include "common/perftrace.hpp"

// signal handler for SIGINT & SIGTERM
#ifdef Q_OS_UNIX
#include <KSignalHandler>
#include <signal.h>
#include <unistd.h>
#endif

#if HAVE_KUSERFEEDBACK
#include "userfeedback/drawyuserfeedbackprovider.hpp"
#endif

using namespace Qt::Literals::StringLiterals;

namespace
{
struct PaintWork {
    qint64 paintNs{0};
    qint64 pixels{0};
    qint64 canvasPixels{0};
    int events{0};
};

thread_local PaintWork *activePaintWork = nullptr;
}

class LagTracingApplication : public QApplication
{
public:
    using QApplication::QApplication;

    bool notify(QObject *receiver, QEvent *event) override
    {
        if (!PerfTrace::enabled()) return QApplication::notify(receiver, event);

        const qint64 started = PerfTrace::nowNs();
        const QEvent::Type type = event->type();
        const char *receiverClass = receiver ? receiver->metaObject()->className() : "null";
        PaintWork work;
        PaintWork *previousPaintWork = activePaintWork;
        if (type == QEvent::UpdateRequest) activePaintWork = &work;
        if (type == QEvent::Paint && activePaintWork) {
            const QRect rect = static_cast<QPaintEvent *>(event)->rect();
            const qint64 pixels = qint64(rect.width()) * rect.height();
            activePaintWork->pixels += pixels;
            if (qstrcmp(receiverClass, "Canvas") == 0) activePaintWork->canvasPixels += pixels;
            ++activePaintWork->events;
        }
        const bool handled = QApplication::notify(receiver, event);
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (type == QEvent::Paint && activePaintWork) activePaintWork->paintNs += elapsed;
        if (type == QEvent::UpdateRequest) activePaintWork = previousPaintWork;
        const bool inputEdge = qstrcmp(receiverClass, "Canvas") == 0
            && (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease
                || type == QEvent::TabletPress || type == QEvent::TabletRelease);
        if (inputEdge || elapsed >= PerfTrace::thresholdNs()) {
            auto log = QMessageLogger(__FILE__, __LINE__, Q_FUNC_INFO, "org.kde.drawy.performance").warning().nospace();
            log
                << "stage=" << (inputEdge ? "input_event" : "qt_event")
                << " total_ms=" << PerfTrace::milliseconds(elapsed)
                << " event_type=" << int(type) << " receiver=" << receiverClass;
            if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease) {
                const auto *mouse = static_cast<QMouseEvent *>(event);
                log << " button=" << int(mouse->button()) << " buttons=" << int(mouse->buttons());
            } else if (type == QEvent::TabletPress || type == QEvent::TabletRelease) {
                const auto *tablet = static_cast<QTabletEvent *>(event);
                log << " button=" << int(tablet->button()) << " buttons=" << int(tablet->buttons());
            }
            if (type == QEvent::UpdateRequest) {
                log << " widget_paint_ms=" << PerfTrace::milliseconds(work.paintNs)
                    << " other_ms=" << PerfTrace::milliseconds(elapsed - work.paintNs)
                    << " paint_events=" << work.events << " paint_pixels=" << work.pixels
                    << " canvas_pixels=" << work.canvasPixels;
            }
        }
        return handled;
    }
};

int main(int argc, char *argv[])
{
    KIconTheme::initTheme();
    LagTracingApplication a{argc, argv};
    // Local prefix installs keep Drawy form plugins beside the executable's
    // prefix, outside Qt's system plugin directories.
    const QDir localPlugins(QDir(a.applicationDirPath()).filePath(u"../lib/plugins"_s));
    if (localPlugins.exists()) {
        a.addLibraryPath(localPlugins.canonicalPath());
    }
    a.setDesktopFileName(u"org.kde.drawy"_s);
    a.setWindowIcon(QIcon(u":/drawy/drawy.svg"_s));

    KStyleManager::initStyle();
    KLocalizedString::setApplicationDomain("drawy"_ba);

#if HAVE_WHATSNEWSNGSUPPORT
    KAboutData aboutData = KAboutData::fromAppStreamForApplication();
    aboutData.setCopyrightStatement(i18nc("Copyright text, keep the © symbol and the en dash for the year range", "© 2025–%1 Drawy authors", u"2026"_s));
    aboutData.setVersion(DRAWY_VERSION);
    aboutData.setComponentName(u"drawy"_s);
#else
    KAboutData aboutData = AboutData();
#endif
    aboutData.addAuthor(i18nc("@info:credit", "Prayag Jain"), i18n("Maintainer"), u"prayagjain2@gmail.com"_s);
    aboutData.addAuthor(i18nc("@info:credit", "Laurent Montel"), i18n("Developer"), u"montel@kde.org"_s);
    aboutData.addAuthor(i18nc("@info:credit", "Abdelhadi Wael"), i18n("GSoc 2026 developper (Improve text component)"), u"waelhadi380@gmail.com"_s);
    aboutData.addAuthor(i18nc("@info:credit", "Nikolay Kochulin"), i18n("Bug Fixing. Import/Export Files"), u"basiqueevangelist@yandex.ru"_s);

    KCrash::initialize();

    QCoreApplication::setApplicationVersion(QString::fromUtf8(DRAWY_VERSION));

    QCommandLineParser parser;
    aboutData.setupCommandLine(&parser);
    const DrawyCommandLineParser commandLineParser(&parser);

    parser.addPositionalArgument(QStringLiteral("file"), i18nc("@info:shell", "An optional argument 'file' "), QStringLiteral("[file]"));
    parser.setApplicationDescription(i18n("Your handy, infinite brainstorming tool!"));

    parser.process(a);
    aboutData.processCommandLine(&parser);

#if HAVE_KUSERFEEDBACK
    if (parser.isSet(commandLineParser.optionParserFromEnum(DrawyCommandLineParser::OptionParser::FeedBack))) {
        auto userFeedback = new DrawyUserFeedbackProvider;
        QTextStream(stdout) << userFeedback->describeDataSources() << '\n';
        delete userFeedback;
        return 0;
    }
#endif

    KAboutData::setApplicationData(aboutData);

    auto w = std::make_unique<MainWindow>(
#if HAVE_WHATSNEWSNGSUPPORT
        aboutData.releases()
#endif
    );
    if (parser.isSet(commandLineParser.optionParserFromEnum(DrawyCommandLineParser::OptionParser::FullScreen))) {
        w->viewFullScreen(true);
    }
    if (parser.isSet(commandLineParser.optionParserFromEnum(DrawyCommandLineParser::OptionParser::Debug))) {
        w->activeDebug();
    }

    const QStringList &args = parser.positionalArguments();

    if (!args.isEmpty()) {
        w->loadFile(args.constFirst());
    }

#ifdef Q_OS_UNIX
    /**
     * Set up signal handler for SIGINT and SIGTERM
     */
    KSignalHandler::self()->watchSignal(SIGINT);
    KSignalHandler::self()->watchSignal(SIGTERM);
    QObject::connect(KSignalHandler::self(), &KSignalHandler::signalReceived, &a, [&w](int signal) {
        if (signal == SIGINT || signal == SIGTERM) {
            printf("Shutting down...\n");
            w->close();
        }
    });
#endif

    w->show();

    if (parser.isSet(DrawyCommandLineParser::optionParserFromEnum(DrawyCommandLineParser::OptionParser::SelfTest))) {
        QTimer::singleShot(std::chrono::milliseconds(250), &a, &QCoreApplication::quit);
    }
    const int ret = a.exec();
    w.reset();
    // KSelectAction & co. delete their menu with deleteLater(): process it now that the event loop is gone
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return ret;
}
