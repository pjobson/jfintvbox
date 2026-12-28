#include "itemsmodel.h"
#include "itemmapper.h"
#include <QJsonArray>
#include <QJsonObject>
#include <algorithm>

static const QString kVideoTypes = QStringLiteral("Movie,Episode,Video,MusicVideo");
static const QString kHiddenTypes =
    QStringLiteral("Audio,MusicAlbum,MusicArtist,Photo,PhotoAlbum,Book,AudioBook,Playlist");

QVariant ItemsModel::data(const QModelIndex &index, int role) const
{
    if (role != ItemRole || !index.isValid() || index.row() >= m_rows.size())
        return {};
    return m_rows.at(index.row());
}

QueryItems ItemsModel::commonQuery() const
{
    return {{"userId", m_client->userId()},
            {"fields", "SortName"},
            {"imageTypeLimit", "1"},
            {"enableImageTypes", "Primary,Backdrop,Thumb"}};
}

void ItemsModel::loadLibraries() { start("/UserViews", {{"userId", m_client->userId()}}, false); }

void ItemsModel::loadContinueWatching()
{
    start("/UserItems/Resume", commonQuery() << QueryItems{{"limit", "20"}, {"mediaTypes", "Video"}}, false);
}

void ItemsModel::loadRecentlyAdded()
{
    start("/Items", commonQuery() << QueryItems{
        {"recursive", "true"}, {"includeItemTypes", kVideoTypes}, {"isMissing", "false"},
        {"sortBy", "DateCreated,SortName"}, {"sortOrder", "Descending,Ascending"}, {"limit", "50"}}, false);
}

void ItemsModel::loadFolder(const QVariantMap &folder, const QString &sortBy, bool descending)
{
    // Rows in the old order must not mix with new ones.
    m_ready = false;
    m_descending = descending;
    clear();
    const QString id = folder["id"].toString(), type = folder["type"].toString();
    if (type == "Series") {
        start(QStringLiteral("/Shows/%1/Seasons").arg(id), commonQuery() << QueryItems{{"isMissing", "false"}}, false);
    } else if (type == "Season" && !folder["seriesId"].toString().isEmpty()) {
        start(QStringLiteral("/Shows/%1/Episodes").arg(folder["seriesId"].toString()),
              commonQuery() << QueryItems{{"seasonId", id}, {"isMissing", "false"}}, true);
    } else {
        start("/Items", commonQuery() << QueryItems{{"parentId", id},
              {"sortBy", sortBy == "SortName" ? sortBy : sortBy + ",SortName"},
              {"sortOrder", QString(descending ? "Descending" : "Ascending") + (sortBy == "SortName" ? "" : ",Ascending")},
              {"excludeItemTypes", kHiddenTypes}, {"isMissing", "false"}}, true);
    }
}

void ItemsModel::clear()
{
    ++m_generation;
    m_pending.clear();
    m_path.clear();
    m_error.clear();
    if (!m_rows.isEmpty()) {
        beginRemoveRows({}, 0, m_rows.size() - 1);
        m_rows.clear();
        endRemoveRows();
        emit countChanged();
    }
    emit loadingChanged();
}

void ItemsModel::search(const QString &text)
{
    // Results of the previous search must not pass for new ones.
    clear();
    if (!text.isEmpty())
        start("/Items", commonQuery() << QueryItems{{"searchTerm", text}, {"recursive", "true"},
              {"includeItemTypes", "Series,BoxSet,Folder," + kVideoTypes}, {"isMissing", "false"},
              {"sortBy", "SortName"}}, true);
}

void ItemsModel::start(const QString &path, const QueryItems &query, bool paged)
{
    m_path = path;
    m_query = query;
    m_paged = paged;
    reload();
}

void ItemsModel::reload()
{
    if (m_path.isEmpty())
        return;
    ++m_generation;
    m_loaded.clear();
    m_pending.clear();
    m_thumbAsked.clear();
    m_replace = true;
    fetch(0);
}

void ItemsModel::ensure(int row)
{
    if (m_paged && !m_replace && row >= 0 && row < m_rows.size())
        fetch(row / PageSize);
}

void ItemsModel::fetch(int page)
{
    if (m_loaded.contains(page) || m_pending.contains(page))
        return;
    m_pending.insert(page);
    emit loadingChanged();

    QueryItems q = m_query;
    if (m_paged)
        q << QueryItems{{"startIndex", QString::number(page * PageSize)}, {"limit", QString::number(PageSize)}};
    m_client->get(m_path, q, this, [this, page, gen = m_generation](const QJsonDocument &doc, const QString &err) {
        if (gen != m_generation)
            return;
        m_pending.remove(page);
        m_error = err;
        if (err.isEmpty())
            apply(page, doc);
        m_ready = true;
        emit loadingChanged();
    });
}

void ItemsModel::apply(int page, const QJsonDocument &doc)
{
    QList<QVariantMap> items;
    for (const QJsonValue &v : doc["Items"].toArray()) {
        const QJsonObject o = v.toObject();
        if (m_path == "/UserViews" && !ItemMapper::isVideoLibrary(o["CollectionType"].toString()))
            continue;
        items << ItemMapper::fromJson(o);
    }
    const int total = m_paged ? doc["TotalRecordCount"].toInt() : items.size();

    if (m_replace) {
        m_replace = false;
        const int old = m_rows.size();
        // Adjust the length without a reset, so views keep their position.
        if (total > old) {
            beginInsertRows({}, old, total - 1);
            m_rows.resize(total);
            endInsertRows();
        } else if (total < old) {
            beginRemoveRows({}, total, old - 1);
            m_rows.resize(total);
            endRemoveRows();
        }
        if (total != old)
            emit countChanged();
    }
    const int first = m_paged ? page * PageSize : 0;
    const int n = qMin(items.size(), m_rows.size() - first);
    for (int i = 0; i < n; ++i)
        m_rows[first + i] = items.at(i);
    m_loaded.insert(page);
    if (n > 0)
        emit dataChanged(index(first), index(first + n - 1), {ItemRole});
}

void ItemsModel::findLetter(const QString &letter)
{
    if (letter == "#" && !m_descending) {
        emit letterFound(0);
        return;
    }
    // The number of items sorted before the letter is the letter's row.
    // Descending, those sorted before the next letter come last instead.
    // (limit=0 means "no limit" to the server, hence 1.)
    QString bound = letter;
    if (m_descending)
        // The server ignores case and sorts symbols before letters, so nothing
        // but more letters can follow "z".
        bound = letter == "#" ? QStringLiteral("A")
            : letter == "Z" ? QStringLiteral("ZZZZZZZZ")
                            : QString(QChar(letter.at(0).unicode() + 1));
    m_client->get(m_path, QueryItems(m_query) << QueryItems{{"nameLessThan", bound}, {"limit", "1"}}, this,
                  [this, gen = m_generation](const QJsonDocument &doc, const QString &err) {
        if (gen != m_generation || !err.isEmpty() || m_rows.isEmpty())
            return;
        const int before = doc["TotalRecordCount"].toInt(), rows = int(m_rows.size());
        emit letterFound(qBound(0, m_descending ? rows - before : before, rows - 1));
    });
}

void ItemsModel::findThumbnail(int row)
{
    const QVariantMap item = get(row);
    const QString id = item["id"].toString();
    if (id.isEmpty() || !item["isFolder"].toBool() || m_thumbAsked.contains(id))
        return;
    m_thumbAsked.insert(id);
    const QueryItems q = commonQuery() << QueryItems{{"parentId", id}, {"recursive", "true"}, {"limit", "1"},
        {"imageTypes", "Primary"}, {"includeItemTypes", "Series," + kVideoTypes}, {"sortBy", "SortName"},
        {"enableTotalRecordCount", "false"}};
    m_client->get("/Items", q, this, [this, row, id](const QJsonDocument &doc, const QString &) {
        const QJsonArray found = doc["Items"].toArray();
        if (found.isEmpty() || get(row)["id"] != id)
            return;
        const QVariantMap child = ItemMapper::fromJson(found.first().toObject());
        m_rows[row]["poster"] = child["poster"];
        m_rows[row]["wide"] = child["wide"];
        emit dataChanged(index(row), index(row), {ItemRole});
    });
}

void ItemsModel::refreshItem(const QString &id)
{
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_rows.at(row)["id"] != id)
            continue;
        m_client->get("/Items/" + id, {{"userId", m_client->userId()}}, this,
                      [this, row, id](const QJsonDocument &doc, const QString &err) {
            if (!err.isEmpty() || get(row)["id"] != id)
                return;
            const QVariantMap fresh = ItemMapper::fromJson(doc.object());
            for (const char *k : {"resume", "progress", "played", "unplayed"})
                m_rows[row][k] = fresh[k];
            emit dataChanged(index(row), index(row), {ItemRole});
        });
        return;
    }
}

void ItemsModel::removeItem(const QString &id)
{
    int row = 0;
    while (row < m_rows.size() && m_rows.at(row)["id"] != id)
        ++row;
    if (row == m_rows.size())
        return;
    beginRemoveRows({}, row, row);
    m_rows.removeAt(row);
    endRemoveRows();
    emit countChanged();
    if (m_replace) {
        reload();
        return;
    }
    if (!m_paged)
        return;
    // The rows after it moved up, so a loaded page may now end with a row from
    // a page which isn't loaded, and answers on their way are off by one.
    const QSet<int> wanted = m_loaded + m_pending;
    ++m_generation;
    m_pending.clear();
    m_loaded.clear();
    for (int page = 0; page * PageSize < m_rows.size(); ++page) {
        const auto rows = m_rows.mid(page * PageSize, PageSize);
        if (std::none_of(rows.begin(), rows.end(), [](const QVariantMap &m) { return m.isEmpty(); }))
            m_loaded.insert(page);
        else if (wanted.contains(page))
            fetch(page);
    }
    emit loadingChanged();
}
