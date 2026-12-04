#include "backend.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace {
constexpr quint32 historyFormat = 1;
const QString pngPrefix = QStringLiteral("data:image/png;base64,");
const auto privateFile = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

QString historyDirectory() {
  return QDir(qEnvironmentVariable(
             "TRAZO_STATE_DIR",
             QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)))
      .absoluteFilePath("query");
}

bool ensureHistoryDirectory(const QString &path) {
  const QFileInfo directory(path);
  auto parent = directory.dir();
  return parent.mkpath(".") &&
         (parent.mkdir(directory.fileName(), privateFile | QFileDevice::ExeOwner) ||
          (directory.isDir() && !directory.isSymLink()));
}

bool isImageAsset(const QString &name) {
  static const QRegularExpression pattern(QStringLiteral("\\A[0-9a-f]{64}\\.png\\z"));
  return pattern.match(name).hasMatch();
}

bool isStoredImage(const QString &path) {
  const QFileInfo file(path);
  return file.isFile() && !file.isSymLink() && file.isReadable();
}

bool readMap(const QString &path, QVariantMap &map) {
  QFile file(path);
  if (!file.exists())
    return true;
  if (!file.open(QIODevice::ReadOnly))
    return false;
  QDataStream stream(&file);
  stream.setVersion(QDataStream::Qt_6_0);
  quint32 version = 0;
  stream >> version;
  if (version != historyFormat)
    return false;
  stream >> map;
  return stream.status() == QDataStream::Ok && stream.atEnd();
}

bool writeMap(const QString &path, const QVariantMap &map) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(privateFile))
    return false;
  QDataStream stream(&file);
  stream.setVersion(QDataStream::Qt_6_0);
  stream << historyFormat << map;
  return stream.status() == QDataStream::Ok && file.commit();
}

bool storeAttachments(const QVariantList &attachments, QVariantList &stored) {
  const auto directory = historyDirectory();
  for (const auto &item : attachments) {
    auto attachment = item.toMap();
    const auto image = attachment.take("image").toString();
    attachment.remove("imageAsset");
    if (image.startsWith(pngPrefix)) {
      const auto bytes = QByteArray::fromBase64(
          image.mid(pngPrefix.size()).toLatin1(),
          QByteArray::AbortOnBase64DecodingErrors);
      if (bytes.isEmpty())
        return false;
      const auto digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256)
                              .toHex();
      const auto name = QString::fromLatin1(digest) + ".png";
      const auto path = directory + '/' + name;
      if (!isStoredImage(path)) {
        QSaveFile imageFile(path);
        if (!imageFile.open(QIODevice::WriteOnly) ||
            !imageFile.setPermissions(privateFile) ||
            imageFile.write(bytes) != bytes.size() || !imageFile.commit())
          return false;
      }
      attachment["imageAsset"] = name;
    } else if (!image.isEmpty()) {
      const QUrl url(image);
      const QFileInfo file(url.toLocalFile());
      const auto name = file.fileName();
      const auto path = directory + '/' + name;
      if (!url.isLocalFile() || !isImageAsset(name) || url.toLocalFile() != path ||
          !isStoredImage(path))
        return false;
      attachment["imageAsset"] = name;
    }
    stored.append(attachment);
  }
  return true;
}

bool restoreAttachments(QVariantMap &entry, QHash<QString, QString> &images) {
  bool complete = true;
  QVariantList attachments;
  const auto directory = historyDirectory();
  for (const auto &item : entry.value("attachments").toList()) {
    auto attachment = item.toMap();
    const auto name = attachment.take("imageAsset").toString();
    if (!name.isEmpty() && !images.contains(name)) {
      const auto path = directory + '/' + name;
      const auto url = isImageAsset(name) && isStoredImage(path)
          ? QUrl::fromLocalFile(path).toString() : QString{};
      images.insert(name, url);
    }
    if (!name.isEmpty()) {
      attachment["image"] = images.value(name);
      complete = complete && !images.value(name).isEmpty();
    }
    attachments.append(attachment);
  }
  entry["attachments"] = attachments;
  return complete;
}

bool editChat(QVariantMap &history, const QString &id,
              const std::function<bool(QVariantMap &)> &edit) {
  auto chats = history.value("chats").toMap();
  auto chat = chats.find(id);
  if (chat == chats.end())
    return false;
  auto entry = chat->toMap();
  if (!edit(entry))
    return false;
  entry["updated"] = QDateTime::currentMSecsSinceEpoch();
  *chat = entry;
  history["chats"] = chats;
  return true;
}
} // namespace

void Backend::setQueryHistoryError(const QString &message) {
  if (m_queryHistoryError == message)
    return;
  m_queryHistoryError = message;
  emit queryHistoryErrorChanged();
}

QVariantMap Backend::queryHistory() {
  QVariantMap history;
  if (!readMap(historyDirectory() + "/history.dat", history)) {
    setQueryHistoryError(tr("Could not read chat history."));
    return {};
  }
  const auto stored = history.value("chats").toMap();
  QList<QVariantMap> chats;
  QHash<QString, QString> images;
  bool complete = true;
  for (const auto &item : stored) {
    auto chat = item.toMap();
    complete = restoreAttachments(chat, images) && complete;
    QVariantList messages;
    for (const auto &item : chat.value("messages").toList()) {
      auto message = item.toMap();
      complete = restoreAttachments(message, images) && complete;
      messages.append(message);
    }
    chat["messages"] = messages;
    chats.append(chat);
  }
  std::sort(chats.begin(), chats.end(), [](const QVariantMap &a, const QVariantMap &b) {
    const auto aTime = a.value("updated").toLongLong();
    const auto bTime = b.value("updated").toLongLong();
    return aTime == bTime ? a.value("id").toString() < b.value("id").toString()
                          : aTime > bTime;
  });
  QVariantList entries;
  for (const auto &chat : chats)
    entries.append(chat);
  setQueryHistoryError(complete ? QString{} : tr("Could not read a chat attachment."));
  return {{"activeId", history.value("activeId").toString()}, {"chats", entries}};
}

bool Backend::editQueryHistory(const std::function<bool(QVariantMap &)> &edit) {
  const auto directory = historyDirectory();
  const auto path = directory + "/history.dat";
  QLockFile lock(path + ".lock");
  if (!ensureHistoryDirectory(directory) || !lock.tryLock(1000)) {
    setQueryHistoryError(tr("Could not save chat history."));
    return false;
  }
  QVariantMap history;
  if (!readMap(path, history)) {
    setQueryHistoryError(tr("Could not read chat history."));
    return false;
  }
  if (!edit(history) || !writeMap(path, history)) {
    setQueryHistoryError(tr("Could not save chat history."));
    return false;
  }
  setQueryHistoryError({});
  return true;
}

QString Backend::newQueryChat() {
  const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
  return editQueryHistory([&](QVariantMap &history) {
    auto chats = history.value("chats").toMap();
    chats[id] = QVariantMap{{"id", id}, {"title", QString{}}, {"prompt", QString{}},
                            {"updated", QDateTime::currentMSecsSinceEpoch()},
                            {"attachments", QVariantList{}},
                            {"messages", QVariantList{}}};
    history["chats"] = chats;
    history["activeId"] = id;
    return true;
  }) ? id : QString{};
}

bool Backend::renameQueryChat(const QString &id, const QString &title) {
  const auto name = title.trimmed();
  if (name.isEmpty() || name.size() > 160) {
    setQueryHistoryError(tr("Choose a chat name between 1 and 160 characters."));
    return false;
  }
  return editQueryHistory([&](QVariantMap &history) {
    return editChat(history, id, [&](QVariantMap &chat) {
      chat["title"] = name;
      return true;
    });
  });
}

bool Backend::activateQueryChat(const QString &id) {
  return editQueryHistory([&](QVariantMap &history) {
    if (!history.value("chats").toMap().contains(id))
      return false;
    history["activeId"] = id;
    return true;
  });
}

bool Backend::saveQueryPrompt(const QString &id, const QString &prompt) {
  return editQueryHistory([&](QVariantMap &history) {
    return editChat(history, id, [&](QVariantMap &chat) {
      chat["prompt"] = prompt;
      return true;
    });
  });
}

bool Backend::saveQueryDraft(const QString &id, const QString &prompt,
                             const QVariantList &attachments) {
  return editQueryHistory([&](QVariantMap &history) {
    return editChat(history, id, [&](QVariantMap &chat) {
      QVariantList stored;
      if (!storeAttachments(attachments, stored))
        return false;
      chat["prompt"] = prompt;
      chat["attachments"] = stored;
      return true;
    });
  });
}

bool Backend::appendQueryTurn(const QString &id, const QString &question,
                              const QString &response,
                              const QVariantList &attachedSelections) {
  return editQueryHistory([&](QVariantMap &history) {
    return editChat(history, id, [&](QVariantMap &chat) {
      QVariantList stored;
      if (!storeAttachments(attachedSelections, stored))
        return false;
      auto messages = chat.value("messages").toList();
      messages.append(QVariantMap{{"authorIsUser", true}, {"body", question},
                                  {"attachments", stored}});
      messages.append(QVariantMap{{"authorIsUser", false}, {"body", response},
                                  {"attachments", QVariantList{}}});
      if (chat.value("title").toString().isEmpty())
        chat["title"] = question.simplified();
      chat["messages"] = messages;
      chat["prompt"] = QString{};
      chat["attachments"] = QVariantList{};
      return true;
    });
  });
}

bool Backend::replaceQueryResponse(const QString &id, int index, const QString &response) {
  return editQueryHistory([&](QVariantMap &history) {
    return editChat(history, id, [&](QVariantMap &chat) {
      auto messages = chat.value("messages").toList();
      if (index < 1 || index != messages.size() - 1 ||
          messages[index].toMap().value("authorIsUser").toBool() ||
          !messages[index - 1].toMap().value("authorIsUser").toBool())
        return false;
      auto message = messages[index].toMap();
      message["body"] = response;
      messages[index] = message;
      chat["messages"] = messages;
      return true;
    });
  });
}

namespace {
QVariantMap activeProfile(const QVariantMap &settings) {
  const auto provider = settings.value("provider").toString();
  const auto model = settings.value("model").toString();
  if (provider.isEmpty() || model.isEmpty())
    return {};
  return {{"provider", provider}, {"model", model}};
}

QVariantList availableProfiles(const QVariantMap &settings) {
  if (settings.contains("profiles"))
    return settings.value("profiles").toList();
  const auto profile = activeProfile(settings);
  return profile.isEmpty() ? QVariantList{} : QVariantList{profile};
}

bool updateProfile(const QString &provider, const QString &model, bool allowNew) {
  const auto directory = historyDirectory();
  const auto path = directory + "/profile.dat";
  QLockFile lock(path + ".lock");
  QVariantMap settings;
  if (!ensureHistoryDirectory(directory) || !lock.tryLock(1000) ||
      !readMap(path, settings))
    return false;

  auto profiles = availableProfiles(settings);
  if (!provider.isEmpty() && !model.isEmpty()) {
    const QVariantMap selected{{"provider", provider}, {"model", model}};
    if (!profiles.contains(selected)) {
      if (!allowNew)
        return false;
      profiles.append(selected);
    }
  } else if (allowNew || !provider.isEmpty() || !model.isEmpty()) {
    return false;
  }
  return writeMap(path, {{"provider", provider}, {"model", model},
                         {"profiles", profiles}});
}
} // namespace

QVariantMap Backend::queryProfile() {
  QVariantMap settings;
  if (!readMap(historyDirectory() + "/profile.dat", settings)) {
    setQueryHistoryError(tr("Could not read the chat profile."));
    return {};
  }
  setQueryHistoryError({});
  return activeProfile(settings);
}

QVariantList Backend::queryProfiles() {
  QVariantMap settings;
  if (!readMap(historyDirectory() + "/profile.dat", settings)) {
    setQueryHistoryError(tr("Could not read the chat profile."));
    return {};
  }
  setQueryHistoryError({});
  return availableProfiles(settings);
}

bool Backend::selectQueryProfile(const QString &provider, const QString &model) {
  const bool saved = updateProfile(provider, model, false);
  setQueryHistoryError(saved ? QString{} : tr("Could not save the chat profile."));
  return saved;
}

bool Backend::saveQueryProfile(const QString &provider, const QString &model) {
  const bool saved = updateProfile(provider.trimmed(), model.trimmed(), true);
  setQueryHistoryError(saved ? QString{} : tr("Could not save the chat profile."));
  return saved;
}
