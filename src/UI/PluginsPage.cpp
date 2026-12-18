/*
** NYANIKO PROJECT, 2026
** PluginsPage.cpp
** File description:
** MEGA-OSC-router
*/

#include "PluginsPage.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <utility>

namespace
{
    enum Column { FileColumn, StatusColumn, ErrorColumn, ColumnCount };

    constexpr auto RefreshInterval = std::chrono::milliseconds(500);

    QString stateText(PluginStatus::State state)
    {
        switch (state) {
            case PluginStatus::State::Running:
                return "Loaded";
            case PluginStatus::State::Stopped:
                return "Stopped";
            case PluginStatus::State::Crashed:
                return "Crashed";
            case PluginStatus::State::NotLoaded:
                return "Not loaded";
        }
        return {};
    }

    bool hasFailed(const PluginStatus &status)
    {
        return status.state == PluginStatus::State::Crashed ||
               status.state == PluginStatus::State::NotLoaded;
    }

    QString toQString(const std::filesystem::path &path)
    {
        return QString::fromStdWString(path.wstring());
    }
}

PluginsPage::PluginsPage(const PluginManager &plugins)
    : _plugins(plugins),
      _summary(new QLabel("No plugin found in the \"plugins\" directory next "
                          "to the router.")),
      _table(new QTableWidget(0, ColumnCount))
{
    this->_table->setHorizontalHeaderLabels({"File", "Status", "Error"});
    this->_table->setColumnWidth(FileColumn, 240);
    this->_table->horizontalHeader()->setStretchLastSection(true);
    this->_table->verticalHeader()->hide();
    this->_table->verticalHeader()->setSectionResizeMode(
        QHeaderView::ResizeToContents);
    this->_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    this->_table->setSelectionMode(QAbstractItemView::NoSelection);
    this->_table->setFocusPolicy(Qt::NoFocus);
    this->_table->setAlternatingRowColors(true);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(this->_summary);
    layout->addWidget(this->_table);

    // Plugins are loaded after the window opens, and may crash at any time.
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this]() { this->refresh(); });
    timer->start(RefreshInterval);
}

void PluginsPage::refresh()
{
    std::vector<PluginStatus> statuses = this->_plugins.statuses();
    const bool dark = this->palette().color(QPalette::Base).lightness() < 128;
    if (statuses == this->_statuses && dark == this->_dark)
        return;
    this->_statuses = std::move(statuses);
    this->_dark = dark;

    const QColor failureColor(dark ? "#ff6b6b" : "#c62828");
    this->_table->setRowCount(static_cast<int>(this->_statuses.size()));
    for (int row = 0; row < this->_table->rowCount(); ++row) {
        const PluginStatus &status =
            this->_statuses[static_cast<std::size_t>(row)];
        const QString texts[ColumnCount] = {
            toQString(status.path.filename()), stateText(status.state),
            QString::fromLocal8Bit(status.error)};
        for (int column = 0; column < ColumnCount; ++column) {
            auto *item = new QTableWidgetItem(texts[column]);
            if (hasFailed(status))
                item->setForeground(failureColor);
            item->setToolTip(column == FileColumn ? toQString(status.path)
                                                  : texts[column]);
            this->_table->setItem(row, column, item);
        }
    }

    const auto failed = std::count_if(this->_statuses.begin(),
                                      this->_statuses.end(), hasFailed);
    if (!this->_statuses.empty())
        this->_summary->setText(QString("%1 found, %2 failed")
                                    .arg(this->_statuses.size())
                                    .arg(failed));
}
