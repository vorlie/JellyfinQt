#include "ui/models/SearchViewModel.hpp"

namespace jellyfinqt::ui {

SearchViewModel::SearchViewModel(core::jellyfin::JellyfinClient &client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    m_debounceTimer.setSingleShot(true);
    m_debounceTimer.setInterval(300);
    connect(&m_debounceTimer, &QTimer::timeout, this, &SearchViewModel::executeSearchNow);
    connect(&m_resultsModel, &MediaListModel::totalCountChanged,
            this, &SearchViewModel::totalCountChanged);
}

QString SearchViewModel::query() const
{
    return m_query;
}

void SearchViewModel::setQuery(const QString &query)
{
    if (m_query == query) {
        return;
    }
    m_query = query;
    emit queryChanged();

    if (m_query.trimmed().isEmpty()) {
        m_debounceTimer.stop();
        ++m_requestGeneration;
        m_resultsModel.clear();
        m_loading = false;
        emit loadingChanged();
        return;
    }

    m_debounceTimer.start();
}

QString SearchViewModel::typeFilter() const
{
    return m_typeFilter;
}

void SearchViewModel::setTypeFilter(const QString &typeFilter)
{
    if (m_typeFilter == typeFilter) {
        return;
    }
    m_typeFilter = typeFilter;
    emit typeFilterChanged();
    if (!m_query.trimmed().isEmpty()) {
        executeSearchNow();
    }
}

bool SearchViewModel::loading() const
{
    return m_loading;
}

int SearchViewModel::totalCount() const
{
    return m_resultsModel.totalCount();
}

QString SearchViewModel::errorMessage() const
{
    return m_errorMessage;
}

MediaListModel *SearchViewModel::resultsModel()
{
    return &m_resultsModel;
}

void SearchViewModel::setDebounceMs(int debounceMs)
{
    m_debounceTimer.setInterval(debounceMs >= 0 ? debounceMs : 0);
}

void SearchViewModel::executeSearchNow()
{
    m_debounceTimer.stop();
    const QString term = m_query.trimmed();
    if (term.isEmpty() || m_client.userId().isEmpty()) {
        m_resultsModel.clear();
        return;
    }

    const int gen = ++m_requestGeneration;
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorMessageChanged();
    }

    m_loading = true;
    emit loadingChanged();

    core::jellyfin::ItemQueryOptions opts;
    opts.searchTerm = term;
    opts.recursive = true;
    opts.limit = 50;
    opts.sortBy = QStringLiteral("SortName");
    opts.sortOrder = QStringLiteral("Ascending");
    if (m_typeFilter.isEmpty()) {
        opts.includeItemTypes = {
            QStringLiteral("Movie"),
            QStringLiteral("Series"),
            QStringLiteral("Episode"),
            QStringLiteral("BoxSet"),
        };
    } else {
        opts.includeItemTypes = {m_typeFilter};
    }

    m_client.fetchItems(opts, [this, gen](auto res) {
        if (gen != m_requestGeneration) {
            return;
        }
        m_loading = false;
        emit loadingChanged();

        if (!res.ok()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
            return;
        }
        m_resultsModel.setItems(res.value().items, res.value().totalRecordCount);
    });
}

void SearchViewModel::clear()
{
    m_debounceTimer.stop();
    ++m_requestGeneration;
    m_query.clear();
    m_typeFilter.clear();
    m_loading = false;
    m_errorMessage.clear();
    m_resultsModel.clear();
    emit queryChanged();
    emit typeFilterChanged();
    emit loadingChanged();
    emit errorMessageChanged();
}

} // namespace jellyfinqt::ui
