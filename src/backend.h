#pragma once
#include <QProcess>
#include <QFileSystemWatcher>
#include <QVariant>
class Backend: public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QVariantList tickets READ tickets NOTIFY boardChanged)
    Q_PROPERTY(QString current READ current NOTIFY boardChanged)
    Q_PROPERTY(QString boardId READ boardId NOTIFY boardChanged)
    Q_PROPERTY(int terminal READ terminal NOTIFY boardChanged)
    int terminalPid=0;
    QFileSystemWatcher watcher;
    QString folderPath,activeTicket;
    QVariantList rows;
    void refresh();
    QString phase="idle";
    void update(QString next){phase=next;emit changed();}
    QProcess worker, picker;
    bool stopped=false;
public:
    Backend();
    int terminal() const {return terminalPid;}
    void followTerminal(int pid,QString name);
    Q_INVOKABLE void focusTerminal();
    QVariantList tickets() const {return rows;}
    QString current() const {return activeTicket;}
    QString boardId() const;
    void watchBoard(QString path);
    QString state() const {return phase;}
    Q_INVOKABLE void respond(QString action);
    Q_INVOKABLE void newRun();
    bool busy() const {return worker.state()!=QProcess::NotRunning;}
    Q_INVOKABLE void start(QString folder,QString prompt,int count,QString team="{}");
    Q_INVOKABLE void stop();
    Q_INVOKABLE void browse();
signals:
    void boardChanged();
    void changed();
    void output(QString text);
    void selected(QString folder);
};
