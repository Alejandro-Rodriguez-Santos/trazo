#include "filepicker.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusObjectPath>
#include <QDBusMetaType>
#include <QDBusArgument>
#include <QUuid>
#include <QUrl>
void FilePicker::open() {choose(false,{});}
void FilePicker::saveAs(const QString &name) {choose(true,name);}
void FilePicker::choose(bool saving,const QString &name) {
    if(!m_request.isEmpty()) return;
    auto bus=QDBusConnection::sessionBus();
    const auto token="trazo"+QUuid::createUuid().toString(QUuid::Id128);
    auto sender=bus.baseService().mid(1); sender.replace('.','_');
    m_request="/org/freedesktop/portal/desktop/request/"+sender+"/"+token;
    m_saving=saving;
    bus.connect("org.freedesktop.portal.Desktop",m_request,"org.freedesktop.portal.Request","Response",this,SLOT(response(uint,QVariantMap)));
    QVariantMap options{{"handle_token",token},{"modal",true}};
    if(saving) options.insert("current_name",name.isEmpty()?QString("document.pdf"):name);
    auto message=QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop","/org/freedesktop/portal/desktop","org.freedesktop.portal.FileChooser",saving?"SaveFile":"OpenFile");
    message.setArguments({QString(),saving?tr("Save PDF as"):tr("Open PDF"),options});
    auto watcher=new QDBusPendingCallWatcher(bus.asyncCall(message),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w) {
        QDBusPendingReply<QDBusObjectPath> reply=*w;
        if(reply.isError()) {m_request.clear();emit error(tr("The desktop file picker is unavailable: %1").arg(reply.error().message()));}
        w->deleteLater();
    });
}
void FilePicker::response(uint code,const QVariantMap &results) {
    QDBusConnection::sessionBus().disconnect("org.freedesktop.portal.Desktop",m_request,"org.freedesktop.portal.Request","Response",this,SLOT(response(uint,QVariantMap)));
    m_request.clear();
    if(code!=0) return;
    const auto uris=qdbus_cast<QStringList>(results.value("uris"));
    if(uris.isEmpty() || !QUrl(uris.first()).isLocalFile()) {emit error(tr("Choose a local PDF file."));return;}
    emit selected(QUrl(uris.first()).toLocalFile(),m_saving);
}
