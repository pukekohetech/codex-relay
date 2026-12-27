#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}


} // namespace

class CodexRelayTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QCoreApplication::setOrganizationName("relaytests"); QStandardPaths::setTestModeEnabled(true); QQuickStyle::setStyle("Material"); }
    void boardUpdatesWithoutProcessExit(){
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QDir root(tmp.path());
        for(QString state: {"doing","done","ready","blocked"})QVERIFY(root.mkdir(state));
        QString ticket="T000-1-plan.md";
        QVERIFY(write(root.filePath("doing/"+ticket),"Role: planner"));
        Backend backend;
        backend.watchBoard(tmp.path());
        QCOMPARE(backend.tickets().size(),1);
        QCOMPARE(backend.tickets().first().toMap()["action"].toString(),"Plan");
        QVERIFY(root.rename("doing/"+ticket,"done/"+ticket));
        QTRY_COMPARE(backend.tickets().first().toMap()["state"].toString(),"done");
        QVERIFY(write(root.filePath("ready/T001-1-build.md"),"Role: builder"));
        QTRY_COMPARE(backend.tickets().size(),2);
        QVERIFY(root.rename("ready/T001-1-build.md","blocked/T001-1-build.md"));
        QTRY_COMPARE(backend.tickets().last().toMap()["state"].toString(),"blocked");
    }
    void permissionModes(){
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        for(QString name: {"agy","codex","foot"}){
            auto exe=tmp.filePath(name);
            QVERIFY(write(exe,R"(#!/bin/bash
set -eu
echo "$0 $*" >>calls
if [[ $0 == */foot && -f cancel ]]; then exit 0; fi
if [[ $0 == */agy ]]; then
    echo 'jetski: no output produced — a tool required the "command" permission that headless mode cannot prompt for, so it was auto-denied.' >&2
    exit 0
fi
for ticket in .codex-relay/*/board/doing/*.md; do mv "$ticket" "$(dirname "$ticket")/../done/"; done
)"));
            QVERIFY(QFile::setPermissions(exe,QFile::ReadOwner|QFile::ExeOwner));
        }
        auto path=qgetenv("PATH");
        qputenv("PATH",tmp.path().toUtf8()+":"+path);
        Backend backend;
        backend.start(tmp.path(),"default",1,R"({"planner":{"agent":"Antigravity"}})");
        QTRY_COMPARE(backend.state(),QString("complete"));
        QTRY_VERIFY(!backend.busy());
        backend.start(tmp.path(),"trusted",1,R"({"planner":{"agent":"Antigravity"},"_policy":{"mode":"trusted","pwd":true}})");
        // No button press: an unattended denial must start interactive review.
        QTRY_COMPARE(backend.state(),QString("complete"));
        QTRY_VERIFY(!backend.busy());
        backend.start(tmp.path(),"fallback",1,R"({"planner":{"agent":"Antigravity"},"_policy":{"mode":"fallback"}})");
        QTRY_COMPARE(backend.state(),QString("complete"));
        QTRY_VERIFY(!backend.busy());
        QVERIFY(write(tmp.filePath("cancel"),""));
        backend.start(tmp.path(),"cancel",1,R"({"planner":{"agent":"Antigravity"},"_policy":{"mode":"trusted"}})");
        QTRY_COMPARE(backend.state(),QString("pending:Antigravity"));
        backend.respond("retry");
        QTRY_COMPARE(backend.state(),QString("approval"));
        backend.stop();
        QTRY_VERIFY(!backend.busy());
        qputenv("PATH",path);
        QFile calls(tmp.filePath("calls"));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        auto text=calls.readAll();
        QCOMPARE(text.count("agy --sandbox -i"),3);
        QCOMPARE(text.count("command(pwd)"),1);
        QCOMPARE(text.count("command(ls)"),0);
        QCOMPARE(text.count("codex exec"),1);
        QVERIFY(!text.contains("skip-permissions"));
    }
    void pendingTicketRecovery(){
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        for(QString name: {"agy","codex","foot"}){
            auto exe=tmp.filePath(name);
            QVERIFY(write(exe,R"(#!/bin/bash
set -eu
echo "$0 $*" >>calls
if [[ $0 == */agy ]]; then echo 'Permission denied'; exit 1; fi
for ticket in .codex-relay/*/board/doing/*.md; do mv "$ticket" "$(dirname "$ticket")/../done/"; done
)"));
            QVERIFY(QFile::setPermissions(exe,QFile::ReadOwner|QFile::ExeOwner));
        }
        auto path=qgetenv("PATH");
        qputenv("PATH",tmp.path().toUtf8()+":"+path);
        for(QString action: {"codex","review","stop"}){
            Backend backend;
            backend.start(tmp.path(),action,2,R"({"_policy":{"mode":"trusted"},"planner":{"agent":"Antigravity"}})");
            QTRY_COMPARE(backend.state(),QString("pending:Antigravity"));
            if(action=="stop"){
                QTemporaryDir other;
                QVERIFY(other.isValid());
                Backend second,duplicate;
                duplicate.start(tmp.path(),"conflict",1);
                second.start(other.path(),"other",1,R"({"_policy":{"mode":"trusted"},"planner":{"agent":"Antigravity"}})");
                QTRY_COMPARE(duplicate.state(),QString("failed"));
                QTRY_COMPARE(second.state(),QString("pending:Antigravity"));
                second.stop();
                QTRY_VERIFY(!second.busy());
                backend.stop();
            }else{
                backend.respond("retry");
                QTRY_COMPARE(backend.state(),QString("pending:Antigravity"));
                backend.respond(action);
            }
            QTRY_VERIFY(!backend.busy());
            QCOMPARE(backend.state(),action=="stop"?"stopped":"complete");
        }
        qputenv("PATH",path);
        QFile calls(tmp.filePath("calls"));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        auto text=calls.readAll();
        QVERIFY(text.contains("codex exec --sandbox workspace-write"));
        QVERIFY(text.contains("agy --sandbox -i"));
    }

    void relayResumes(){
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto exe=tmp.filePath("codex");
        QVERIFY(write(exe,R"(#!/bin/bash
set -eu
cd .codex-relay/*
test -s roles/planner.md
test -s AGENTS.md
test -s PROJECT.md
for f in board/doing/*.md; do
    if [[ $f == *T000* ]]; then echo 'Role: builder' >board/ready/T001.md; fi
    mv "$f" board/done/
done
echo "$0 $*" >>../../calls
)"));
        QVERIFY(QFile::setPermissions(exe,QFile::ReadOwner|QFile::ExeOwner));
        QVERIFY(QFile::link(exe,tmp.filePath("agy")));
        QVERIFY(write(tmp.filePath("AGENTS.md"),"existing\n"));
        auto path=qgetenv("PATH");
        qputenv("PATH",tmp.path().toUtf8()+":"+path);
        Backend backend;
        for(int expected: {1,2,2}){
            backend.start(tmp.path(),"test prompt",1,R"({"_policy":{"mode":"trusted"},"builder":{"agent":"Antigravity","level":"high","model":"test-model"}})");
            QTRY_VERIFY_WITH_TIMEOUT(!backend.busy(),5000);
            QCOMPARE(lines(tmp.filePath("calls")),expected);
        }
        qputenv("PATH",path);
        QFile calls(tmp.filePath("calls"));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        QVERIFY(calls.readLine().contains("codex exec --sandbox workspace-write"));
        QVERIFY(calls.readLine().contains("agy --sandbox --mode accept-edits --model test-model --effort high -p"));
        QFile original(tmp.filePath("AGENTS.md"));
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(),"existing\n");
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void windowLoads() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QVERIFY(item(window->contentItem(),"go"));
        QTest::keyClick(window,Qt::Key_T,Qt::ControlModifier);
        auto dialog=window->findChild<QObject *>("teamDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY(warnings.isEmpty());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(CodexRelayTests)
#include "codex-relay_tests.moc"
