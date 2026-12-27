// codex-relay — one line on what it does.

#include <QGuiApplication>
#include <QFile>
#include <QDir>
#include <QCryptographicHash>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("pukekohetech");
    app.setApplicationName("codex-relay");
    app.setApplicationVersion("0.1.0");

    // Matches the window to codex-relay.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("codex-relay");
    app.setWindowIcon(QIcon::fromTheme("codex-relay", QIcon(":/codex-relay.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;
    if(app.arguments().size()>=3 && app.arguments().at(1)=="--board")
        backend.watchBoard(app.arguments().at(2));
    if(app.arguments().size()==5 && app.arguments().at(1)=="--board")
        backend.followTerminal(app.arguments().at(3).toInt(),app.arguments().at(4));

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    if (app.arguments().size()==3 && app.arguments().at(1)=="--load") {
        QDir job(app.arguments().at(2));
        QFile project(job.filePath("PROJECT.md"));
        if (!project.open(QIODevice::ReadOnly)) return 2;
        QByteArray body=project.readAll();
        if (!body.startsWith("# Goal\n")) return 2;
        auto prompt=body.mid(7);
        auto id=QCryptographicHash::hash(prompt,QCryptographicHash::Sha256).toHex().left(16);
        if (job.dirName()!=QString::fromLatin1(id)) return 2;
        auto board=job.absoluteFilePath("board");
        if (!job.cdUp() || job.dirName()!=".codex-relay" || !job.cdUp()) return 2;
        backend.watchBoard(board);
        QMetaObject::invokeMethod(engine.rootObjects().first(),"loadRun",
            Q_ARG(QVariant,job.absolutePath()),Q_ARG(QVariant,QString::fromUtf8(prompt)));
    }
    return app.exec();
}
