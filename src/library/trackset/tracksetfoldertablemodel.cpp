#include "library/trackset/tracksetfoldertablemodel.h"

#include "library/dao/trackschema.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/trackset/tracksetfolderstorage.h"
#include "moc_tracksetfoldertablemodel.cpp"
#include "util/db/fwdsqlquery.h"

TrackSetFolderTableModel::TrackSetFolderTableModel(QObject* pParent,
        TrackCollectionManager* pTrackCollectionManager,
        TrackSetType type)
        : TrackSetTableModel(pParent,
                  pTrackCollectionManager,
                  type == TrackSetType::Playlist
                          ? "mixxx.db.model.playlist_folder"
                          : "mixxx.db.model.crate_folder"),
          m_type(type) {
}

void TrackSetFolderTableModel::selectFolder(TrackSetFolderId folderId) {
    VERIFY_OR_DEBUG_ASSERT(folderId.isValid()) {
        return;
    }
    if (folderId == m_selectedFolder) {
        select();
        return;
    }
    if (m_selectedFolder.isValid()) {
        m_searchTexts.insert(m_selectedFolder, currentSearch());
    }
    m_selectedFolder = folderId;

    const QString viewName = QStringLiteral("track_set_folder_%1").arg(folderId.toString());
    QStringList columns = {
            LIBRARYTABLE_ID,
            QStringLiteral("'' AS ") + LIBRARYTABLE_PREVIEW,
            LIBRARYTABLE_COVERART_DIGEST + QStringLiteral(" AS ") + LIBRARYTABLE_COVERART};
    FwdSqlQuery(m_database,
            QStringLiteral("CREATE TEMPORARY VIEW IF NOT EXISTS %1 AS "
                           "SELECT %2 FROM %3 WHERE %4 IN (%5) AND %6=0")
                    .arg(viewName,
                            columns.join(","),
                            LIBRARY_TABLE,
                            LIBRARYTABLE_ID,
                            TrackSetFolderStorage::formatSubselectQueryForTrackIds(
                                    m_type, folderId),
                            LIBRARYTABLE_MIXXXDELETED))
            .execPrepared();

    columns[1] = LIBRARYTABLE_PREVIEW;
    columns[2] = LIBRARYTABLE_COVERART;
    setTable(viewName,
            LIBRARYTABLE_ID,
            columns,
            m_pTrackCollectionManager->internalCollection()->getTrackSource());
    setSearch(m_searchTexts.value(m_selectedFolder));
    setDefaultSort(fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_ARTIST), Qt::AscendingOrder);
}

TrackModel::Capabilities TrackSetFolderTableModel::getCapabilities() const {
    return Capability::AddToTrackSet |
            Capability::AddToAutoDJ |
            Capability::EditMetadata |
            Capability::LoadToDeck |
            Capability::LoadToSampler |
            Capability::LoadToPreviewDeck |
            Capability::ResetPlayed |
            Capability::Hide |
            Capability::RemoveFromDisk |
            Capability::Analyze |
            Capability::Properties |
            Capability::Sorting;
}

QString TrackSetFolderTableModel::modelKey(bool noSearch) const {
    const QString key = QStringLiteral("folder:") + m_selectedFolder.toString();
    return noSearch ? key : key + QChar('#') + currentSearch();
}
