#include "ui/models/LibraryViewModel.hpp"

#include <utility>

namespace jellyfinqt::ui {

LibraryViewModel::LibraryViewModel(core::jellyfin::JellyfinClient &client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    connect(&m_itemsModel, &MediaListModel::totalCountChanged,
            this, &LibraryViewModel::totalCountChanged);

    m_itemsModel.setFetchMoreCallback([this](int nextStartIndex) {
        fetchPage(nextStartIndex, false);
    });
}

MediaListModel *LibraryViewModel::itemsModel()
{
    return &m_itemsModel;
}

QString LibraryViewModel::libraryId() const
{
    return m_libraryId;
}

QString LibraryViewModel::libraryName() const
{
    return m_libraryName;
}

QString LibraryViewModel::collectionType() const
{
    return m_collectionType;
}

int LibraryViewModel::totalCount() const
{
    return m_itemsModel.totalCount();
}

bool LibraryViewModel::loading() const
{
    return m_loading;
}

QString LibraryViewModel::sortBy() const
{
    return m_sortBy;
}

QString LibraryViewModel::sortOrder() const
{
    return m_sortOrder;
}

bool LibraryViewModel::unplayedOnly() const
{
    return m_unplayedOnly;
}

QString LibraryViewModel::errorMessage() const
{
    return m_errorMessage;
}

void LibraryViewModel::openLibrary(const QString &libraryId,
                                   const QString &libraryName,
                                   const QString &collectionType)
{
    m_libraryId = libraryId;
    m_libraryName = libraryName;
    m_collectionType = collectionType;
    emit libraryChanged();
    refresh();
}

void LibraryViewModel::setSortBy(const QString &sortBy)
{
    if (m_sortBy == sortBy || sortBy.isEmpty()) {
        return;
    }
    m_sortBy = sortBy;
    emit queryChanged();
    refresh();
}

void LibraryViewModel::toggleSortOrder()
{
    m_sortOrder = (m_sortOrder == QLatin1String("Ascending"))
        ? QStringLiteral("Descending")
        : QStringLiteral("Ascending");
    emit queryChanged();
    refresh();
}

void LibraryViewModel::setUnplayedOnly(bool unplayedOnly)
{
    if (m_unplayedOnly == unplayedOnly) {
        return;
    }
    m_unplayedOnly = unplayedOnly;
    emit queryChanged();
    refresh();
}

void LibraryViewModel::refresh()
{
    if (m_libraryId.isEmpty() || m_client.userId().isEmpty()) {
        return;
    }
    m_itemsModel.clear();
    fetchPage(0, true);
}

void LibraryViewModel::clear()
{
    ++m_requestGeneration;
    m_libraryId.clear();
    m_libraryName.clear();
    m_collectionType.clear();
    m_itemsModel.clear();
    m_loading = false;
    m_errorMessage.clear();
    emit libraryChanged();
    emit loadingChanged();
    emit errorMessageChanged();
}

QStringList LibraryViewModel::itemTypesForCollection(const QString &collectionType) const
{
    if (collectionType == QLatin1String("movies")) {
        return {QStringLiteral("Movie")};
    }
    if (collectionType == QLatin1String("tvshows")) {
        return {QStringLiteral("Series")};
    }
    if (collectionType == QLatin1String("boxsets")) {
        return {QStringLiteral("BoxSet")};
    }
    return {};
}

void LibraryViewModel::fetchPage(int startIndex, bool reset)
{
    const int gen = reset ? ++m_requestGeneration : m_requestGeneration;
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorMessageChanged();
    }

    m_loading = true;
    m_itemsModel.setLoading(true);
    emit loadingChanged();

    core::jellyfin::ItemQueryOptions opts;
    opts.parentId = m_libraryId;
    opts.includeItemTypes = itemTypesForCollection(m_collectionType);
    opts.sortBy = m_sortBy;
    opts.sortOrder = m_sortOrder;
    if (m_unplayedOnly) {
        opts.filters = {QStringLiteral("IsUnplayed")};
    }
    opts.startIndex = startIndex;
    opts.limit = 60;
    opts.recursive = true;

    m_client.fetchItems(opts, [this, gen, reset](auto res) {
        if (gen != m_requestGeneration) {
            return;
        }
        m_loading = false;
        m_itemsModel.setLoading(false);
        emit loadingChanged();

        if (!res.ok()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
            return;
        }

        if (reset) {
            m_itemsModel.setItems(res.value().items, res.value().totalRecordCount);
        } else {
            m_itemsModel.appendItems(res.value().items, res.value().totalRecordCount);
        }
    });
}

} // namespace jellyfinqt::ui
