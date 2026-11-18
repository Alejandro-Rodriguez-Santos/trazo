#pragma once
#include <QObject>
#include <QVariantMap>
class FilePicker : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    Q_INVOKABLE void open();
    Q_INVOKABLE void saveAs(const QString &name);
signals:
    void selected(const QString &path,bool saving);
    void error(const QString &message);
private slots:
    void response(uint code,const QVariantMap &results);
private:
    void choose(bool saving,const QString &name);
    QString m_request;
    bool m_saving=false;
};
