#include "backend.h"
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <signal.h>
#include <QCoreApplication>
#include <QSocketNotifier>
#include <sys/pidfd.h>
#include <unistd.h>

static QString read(QString path){
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}
Backend::Backend(){
    connect(&watcher,&QFileSystemWatcher::directoryChanged,this,&Backend::refresh);
    worker.setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);
    connect(&worker,&QProcess::readyReadStandardError,this,[this]{
        worker.setReadChannel(QProcess::StandardError);
        while(worker.canReadLine()){
            QString line=QString::fromUtf8(worker.readLine()).trimmed();
            if(line=="review-needed"){
                if(QCoreApplication::applicationName()=="codex-relay")
                    QProcess::startDetached("/usr/bin/notify-send",{"Codex Relay","Opening Antigravity review. Check the terminal for approval requests."});
                continue;
            }
            if(line.startsWith("pid:")){followTerminal(line.mid(4).toInt(),activeTicket);continue;}
            if(line.startsWith("board:")){watchBoard(line.mid(6));continue;}
            if(line.startsWith("ticket:")){activeTicket=line.mid(7);refresh();continue;}
            if(line.startsWith("pending:") || QStringList{"approval","terminal","running","blocked","complete","limit","failed"}.contains(line))
            {
                update(line);
                if(line=="approval" && QCoreApplication::applicationName()=="codex-relay")
                    QProcess::startDetached("/usr/bin/notify-send",{"Codex Relay","Antigravity needs approval. Choose Review and resume in Relay."});
            }
            else emit output(line+"\n");
        }
        worker.setReadChannel(QProcess::StandardOutput);
    });
    connect(&worker,&QProcess::stateChanged,this,&Backend::changed);
    connect(&worker,&QProcess::readyReadStandardOutput,this,[this]{emit output(QString::fromUtf8(worker.readAllStandardOutput()));});
    connect(&worker,&QProcess::finished,this,[this](int code){
        refresh();
        if(stopped || code)update(stopped?"stopped":"failed");
        emit output(stopped?"Stopped":code?"Run failed":"Run ended");
    });
    connect(&worker,&QProcess::errorOccurred,this,[this]{if(!stopped){update("failed");emit output(worker.errorString());}});
    connect(&picker,&QProcess::finished,this,[this](int code){
        auto path=QString::fromUtf8(picker.readAllStandardOutput()).trimmed();
        if(code) emit output(QString::fromUtf8(picker.readAllStandardError()));
        else if(!path.isEmpty())emit selected(path);
    });
}
void Backend::browse(){
    if(picker.state()==QProcess::NotRunning)
        picker.start("/usr/bin/python3",{"-I","-c",read(":/pick.py")});
}
void Backend::start(QString folder,QString prompt,int count,QString team){
    if(busy() || count<1 || count>100) return;
    stopped=false;
    watchBoard({});
    update("running");
    QJsonObject files;
    QDirIterator it(":/relay",QDir::Files,QDirIterator::Subdirectories);
    while(it.hasNext()){
        auto path=it.next();
        files.insert(path.mid(8),read(path));
    }
    worker.setWorkingDirectory(QDir::homePath());
    worker.start("/usr/bin/python3",{"-I","-u","-c",read(":/runner.py")});
    worker.write(QJsonDocument(QJsonArray{folder,prompt,count,files,QJsonDocument::fromJson(team.toUtf8()).object(),read(":/handover.py")}).toJson(QJsonDocument::Compact)+"\n");
}
void Backend::stop(){
    auto pid=worker.processId();
    if(pid>1){
        stopped=true;
        kill(-pid,SIGTERM);
        QTimer::singleShot(3000,this,[this,pid]{if(worker.processId()==pid)kill(-pid,SIGKILL);});
    }
}

void Backend::respond(QString action){
    if(!busy() || (!phase.startsWith("pending:") && phase!="approval"))return;
    update("running");
    worker.write(action.toUtf8()+"\n");
}
void Backend::newRun(){
    QProcess::startDetached(QCoreApplication::applicationFilePath(),QStringList{});
}

QString Backend::boardId() const {
    return folderPath.isEmpty()?QString():QFileInfo(folderPath).dir().dirName();
}

void Backend::watchBoard(QString path){
    if(!watcher.directories().isEmpty()) watcher.removePaths(watcher.directories());
    folderPath=path;
    activeTicket.clear();
    if(!path.isEmpty()){
        for(auto state: {"ready","doing","done","blocked"})
            watcher.addPath(path+"/"+state);
    }
    refresh();
}

void Backend::refresh(){
    QMap<QString,QVariant> sorted;
    if(!folderPath.isEmpty()){
        for(QString state: {"ready","doing","done","blocked"}){
            QDir dir(folderPath+"/"+state);
            for(auto name: dir.entryList({"*.md"},QDir::Files|QDir::NoSymLinks)){
                auto label=QFileInfo(name).completeBaseName().split('-');
                auto task=label.value(0);
                auto action=label.mid(2).join(" ");
                if(action.isEmpty()) action=label.mid(1).join(" ");
                if(!action.isEmpty()) action[0]=action.at(0).toUpper();
                sorted[name]=QVariantMap{{"name",name},{"task",task},{"action",action},{"state",state}};
            }
        }
    }
    rows=sorted.values();
    emit boardChanged();
}

void Backend::followTerminal(int pid,QString name){
    if(pid<=1 || name.isEmpty())return;
    int fd=pidfd_open(pid,0);
    if(fd<0)return;
    terminalPid=pid;
    activeTicket=name;
    auto notifier=new QSocketNotifier(fd,QSocketNotifier::Read,this);
    connect(notifier,&QSocketNotifier::activated,this,[this,notifier,pid,fd]{
        notifier->setEnabled(false);
        close(fd);
        notifier->deleteLater();
        if(terminalPid==pid){terminalPid=0;refresh();}
    });
    emit boardChanged();
}
void Backend::focusTerminal(){
    if(terminalPid>1)
        QProcess::startDetached("hyprctl",{"dispatch",QString("hl.dsp.focus({ window = \"pid:%1\" })").arg(terminalPid)});
}
