#pragma once
#include "jellyfinclient.h"
#include <QAbstractListModel>
#include <QSet>
#include <QVariantMap>

// A list of Jellyfin items. Folders are loaded sparsely, 50 rows at a time:
// the row count is the server's total, and a page is fetched when one of its
// rows is first shown.
class ItemsModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(JellyfinClient *client MEMBER m_client)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // True once the first page has arrived (or failed).
    Q_PROPERTY(bool ready READ ready NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY loadingChanged)
public:
    static constexpr int PageSize = 50;
    enum Roles { ItemRole = Qt::UserRole + 1 };

    explicit ItemsModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{ItemRole, "item"}}; }

    int count() const { return m_rows.size(); }
    bool loading() const { return !m_pending.isEmpty(); }
    bool ready() const { return m_ready; }
    QString error() const { return m_error; }

public slots:
    void loadLibraries();
    void loadContinueWatching();
    void loadRecentlyAdded();
    // sortBy is one of Jellyfin's names. Seasons and episodes ignore the sorting:
    // they are always in the order of their numbers.
    void loadFolder(const QVariantMap &folder, const QString &sortBy = "SortName", bool descending = false);
    // Finds items by name in all libraries. An empty text clears the list.
    void search(const QString &text);
    // Fetches everything again, keeping current rows until the answer arrives.
    void reload();
    // Makes sure the page holding this row is loaded or on its way.
    void ensure(int row);
    QVariantMap get(int row) const { return m_rows.value(row); }
    // Emits letterFound with the first row at or after the letter, in a
    // folder sorted by title. "#" stands for everything sorted before "A".
    void findLetter(const QString &letter);
    // Finds a picture inside a folder which has none of its own.
    void findThumbnail(int row);
    // Fetches one item's watched state again.
    void refreshItem(const QString &id);
    // Takes out an item which was deleted on the server.
    void removeItem(const QString &id);

signals:
    void countChanged();
    void loadingChanged();
    void letterFound(int row);

private:
    void clear();
    void start(const QString &path, const QueryItems &query, bool paged);
    void fetch(int page);
    void apply(int page, const QJsonDocument &doc);
    QueryItems commonQuery() const;

    JellyfinClient *m_client = nullptr;
    QList<QVariantMap> m_rows;
    QString m_path, m_error;
    QueryItems m_query;
    QSet<int> m_loaded, m_pending;
    QSet<QString> m_thumbAsked;
    int m_generation = 0; // discards answers to superseded requests
    bool m_descending = false;
    bool m_paged = false;
    bool m_ready = false;
    bool m_replace = false;
};
