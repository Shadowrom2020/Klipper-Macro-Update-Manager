// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/ProjectExplorer.h"

#include <QContextMenuEvent>
#include <QDropEvent>
#include <QEvent>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QPalette>

namespace kmm {

static constexpr int ROLE_PROJECT_ID = Qt::UserRole + 1;
static constexpr int ROLE_MACRO_ID = Qt::UserRole + 2;
static constexpr int ROLE_IS_PROJECT = Qt::UserRole + 3;
static constexpr int ROLE_KIND = Qt::UserRole + 4;
static constexpr int ROLE_CATEGORY = Qt::UserRole + 5;
static constexpr int ROLE_KEY = Qt::UserRole + 6; // "p<id>" or "p<id>/<category>"

static const char* UNCATEGORIZED = "Uncategorized";

static QString projectKey(int projectId) {
    return QString("p%1").arg(projectId);
}

static QString categoryKey(int projectId, const QString& category) {
    return QString("p%1/%2").arg(projectId).arg(category);
}

ProjectExplorer::ProjectExplorer(ProjectManager& pm, QWidget* parent)
    : QTreeWidget(parent), m_pm(pm) {
    setHeaderLabel("Projects / Categories / Macros");
    setRootIsDecorated(true);
    setAlternatingRowColors(true);
    applyRowColors();
    header()->setStretchLastSection(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::InternalMove);

    connect(this, &QTreeWidget::itemClicked, this, &ProjectExplorer::onItemClicked);
    connect(this, &QTreeWidget::currentItemChanged, this, &ProjectExplorer::onCurrentItemChanged);
    connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* item) {
        if (!m_refreshing)
            m_collapsed.remove(item->data(0, ROLE_KEY).toString());
    });
    connect(this, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* item) {
        if (!m_refreshing)
            m_collapsed.insert(item->data(0, ROLE_KEY).toString());
    });

    // start with all projects collapsed, as before
    for (const auto& proj : m_pm.listProjects())
        m_collapsed.insert(projectKey(proj.id));
    refresh();
}

ProjectExplorer::Kind ProjectExplorer::kindOf(const QTreeWidgetItem* item) {
    return static_cast<Kind>(item->data(0, ROLE_KIND).toInt());
}

/// Every other row a neutral grey a little lighter than the background, and the row under the
/// mouse clearly lighter still (in a light theme: darker). The Windows style tints the
/// alternate rows blue, which reads like a selection, and its hover tint is hard to see.
/// Hover and selection go through the style sheet because the native style paints them on top
/// of the palette; the selection keeps the palette's highlight.
void ProjectExplorer::applyRowColors() {
    QPalette pal = palette();
    const int base = pal.color(QPalette::Base).lightness();
    const bool dark = base < 128;
    const QColor alternate =
        QColor::fromHsl(0, 0, dark ? qMin(255, base + 18) : qMax(0, base - 14));
    const QColor hover = QColor::fromHsl(0, 0, dark ? qMin(255, base + 48) : qMax(0, base - 36));
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
        pal.setColor(group, QPalette::AlternateBase, alternate);
    setPalette(pal);
    setStyleSheet(
        QString("QTreeView { alternate-background-color: %1; }"
                "QTreeView::item:hover { background-color: %2; }"
                "QTreeView::item:selected, QTreeView::item:selected:hover {"
                " background-color: palette(highlight); color: palette(highlighted-text); }")
            .arg(alternate.name(), hover.name()));
}

void ProjectExplorer::changeEvent(QEvent* event) {
    QTreeWidget::changeEvent(event);
    // Follow a light/dark switch; PaletteChange itself would loop through setPalette.
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::ThemeChange)
        applyRowColors();
}

void ProjectExplorer::refresh() {
    // keep the selection across the rebuild
    std::optional<int> selectedMacro;
    QString selectedKey;
    if (auto* cur = currentItem()) {
        if (kindOf(cur) == Kind::Macro)
            selectedMacro = cur->data(0, ROLE_MACRO_ID).toInt();
        else
            selectedKey = cur->data(0, ROLE_KEY).toString();
    }

    m_refreshing = true;
    clear();
    const QStringList categories = m_pm.listCategories();
    QTreeWidgetItem* toSelect = nullptr;

    for (const auto& proj : m_pm.listProjects()) {
        auto* projItem = new QTreeWidgetItem(this);
        projItem->setText(0, QString("%1  [%2/%3]").arg(proj.name, proj.vendor, proj.model));
        projItem->setData(0, ROLE_PROJECT_ID, proj.id);
        projItem->setData(0, ROLE_IS_PROJECT, true);
        projItem->setData(0, ROLE_KIND, static_cast<int>(Kind::Project));
        projItem->setData(0, ROLE_KEY, projectKey(proj.id));
        projItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);

        auto makeCategory = [&](const QString& name, bool real) {
            auto* catItem = new QTreeWidgetItem(projItem);
            catItem->setText(0, real ? name : QString(UNCATEGORIZED));
            catItem->setData(0, ROLE_PROJECT_ID, proj.id);
            catItem->setData(0, ROLE_IS_PROJECT, false);
            catItem->setData(0, ROLE_KIND, static_cast<int>(Kind::Category));
            catItem->setData(0, ROLE_CATEGORY, name);
            catItem->setData(0, ROLE_KEY, categoryKey(proj.id, name));
            Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled;
            if (real)
                flags |= Qt::ItemIsDragEnabled;
            catItem->setFlags(flags);
            QFont font = catItem->font(0);
            font.setBold(real);
            font.setItalic(!real);
            catItem->setFont(0, font);
            return catItem;
        };

        QHash<QString, QTreeWidgetItem*> catItems;
        for (const auto& name : categories)
            catItems[name] = makeCategory(name, true);
        QTreeWidgetItem* uncategorized = nullptr;

        for (const auto& macro : m_pm.listMacros(proj.id)) {
            const QString cat = macro.category.trimmed();
            QTreeWidgetItem* parentItem = catItems.value(cat);
            if (!parentItem) {
                if (!uncategorized)
                    uncategorized = makeCategory({}, false);
                parentItem = uncategorized;
            }
            auto* macroItem = new QTreeWidgetItem(parentItem);
            macroItem->setText(0, macro.macroName);
            macroItem->setData(0, ROLE_MACRO_ID, macro.id);
            macroItem->setData(0, ROLE_PROJECT_ID, proj.id);
            macroItem->setData(0, ROLE_IS_PROJECT, false);
            macroItem->setData(0, ROLE_KIND, static_cast<int>(Kind::Macro));
            macroItem->setData(0, ROLE_CATEGORY, cat);
            macroItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
            if (selectedMacro && *selectedMacro == macro.id)
                toSelect = macroItem;
        }

        for (int i = 0; i < projItem->childCount(); ++i) {
            auto* catItem = projItem->child(i);
            catItem->setText(0,
                             QString("%1  (%2)").arg(catItem->text(0)).arg(catItem->childCount()));
            const QString key = catItem->data(0, ROLE_KEY).toString();
            catItem->setExpanded(!m_collapsed.contains(key));
            if (!selectedMacro && key == selectedKey)
                toSelect = catItem;
        }
        projItem->setExpanded(!m_collapsed.contains(projectKey(proj.id)));
        if (!selectedMacro && projectKey(proj.id) == selectedKey)
            toSelect = projItem;
    }
    if (toSelect) {
        setCurrentItem(toSelect);
        scrollToItem(toSelect);
    }
    m_refreshing = false;
}

// ── drag and drop ─────────────────────────────────────────────────────────────
std::optional<ProjectExplorer::Target> ProjectExplorer::dropTarget(QDropEvent* event) const {
    QTreeWidgetItem* src = currentItem();
    QTreeWidgetItem* target = itemAt(event->position().toPoint());
    if (!src || !target || target == src)
        return std::nullopt;
    if (src->data(0, ROLE_PROJECT_ID) != target->data(0, ROLE_PROJECT_ID))
        return std::nullopt; // only within one printer
    const auto pos = dropIndicatorPosition();
    QTreeWidgetItem* parentItem = target->parent();

    if (kindOf(src) == Kind::Macro) {
        if (kindOf(target) == Kind::Category) {
            if (pos == QAbstractItemView::AboveItem)
                return std::nullopt;
            Target t;
            t.category = target->data(0, ROLE_CATEGORY).toString();
            // dropped right below an open category: first place in it
            if (pos == QAbstractItemView::BelowItem && target->isExpanded() &&
                target->childCount() > 0)
                t.before = target->child(0)->data(0, ROLE_MACRO_ID).toInt();
            return t;
        }
        if (kindOf(target) == Kind::Macro) {
            Target t;
            t.category = target->data(0, ROLE_CATEGORY).toString();
            if (pos == QAbstractItemView::BelowItem) {
                const int next = parentItem->indexOfChild(target) + 1;
                if (next < parentItem->childCount())
                    t.before = parentItem->child(next)->data(0, ROLE_MACRO_ID).toInt();
            } else {
                t.before = target->data(0, ROLE_MACRO_ID).toInt();
            }
            if (t.before && *t.before == src->data(0, ROLE_MACRO_ID).toInt())
                return std::nullopt;
            return t;
        }
        return std::nullopt;
    }

    if (kindOf(src) == Kind::Category) {
        if (kindOf(target) == Kind::Project)
            return pos == QAbstractItemView::OnItem ? std::optional<Target>(Target{})
                                                    : std::nullopt;
        if (kindOf(target) != Kind::Category)
            return std::nullopt;
        const QString targetName = target->data(0, ROLE_CATEGORY).toString();
        if (targetName.isEmpty())
            return std::nullopt; // "Uncategorized" always stays last
        Target t;
        if (pos == QAbstractItemView::BelowItem) {
            const int next = parentItem->indexOfChild(target) + 1;
            if (next < parentItem->childCount())
                t.beforeCategory = parentItem->child(next)->data(0, ROLE_CATEGORY).toString();
        } else {
            t.beforeCategory = targetName;
        }
        return t;
    }
    return std::nullopt;
}

void ProjectExplorer::dragMoveEvent(QDragMoveEvent* event) {
    QTreeWidget::dragMoveEvent(event); // updates dropIndicatorPosition()
    if (!dropTarget(event))
        event->ignore();
}

void ProjectExplorer::dropEvent(QDropEvent* event) {
    // The move is done in the database and the tree rebuilt from it; letting
    // QTreeWidget move the items itself would leave tree and database apart.
    const auto target = dropTarget(event);
    QTreeWidgetItem* src = currentItem();
    event->setDropAction(Qt::IgnoreAction);
    event->accept();
    if (!target || !src)
        return;
    if (kindOf(src) == Kind::Macro)
        moveMacro(src->data(0, ROLE_MACRO_ID).toInt(), target->category, target->before);
    else
        moveCategory(src->data(0, ROLE_CATEGORY).toString(), target->beforeCategory);
}

// ── moving ────────────────────────────────────────────────────────────────────
void ProjectExplorer::moveMacro(int macroId, const QString& category, std::optional<int> before) {
    const auto macro = m_pm.getMacro(macroId);
    if (!macro)
        return;
    QList<QPair<int, QString>> order;
    for (const auto& m : m_pm.listMacros(macro->projectId))
        if (m.id != macroId)
            order.append({m.id, m.category.trimmed()});

    qsizetype at = order.size();
    if (before) {
        for (qsizetype i = 0; i < order.size(); ++i)
            if (order[i].first == *before)
                at = i;
    } else {
        for (qsizetype i = 0; i < order.size(); ++i)
            if (order[i].second == category)
                at = i + 1; // after the last macro of that category
    }
    order.insert(at, {macroId, category});
    try {
        m_pm.placeMacros(order);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Move Macro", e.what());
    }
    afterChange(macroId);
}

void ProjectExplorer::moveCategory(const QString& name, const QString& before) {
    QStringList order = m_pm.listCategories();
    order.removeAll(name);
    const qsizetype at = before.isEmpty() ? order.size() : order.indexOf(before);
    order.insert(at < 0 ? order.size() : at, name);
    try {
        m_pm.setCategoryOrder(order);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Move Category", e.what());
    }
    afterChange(std::nullopt, name);
}

void ProjectExplorer::moveBy(QTreeWidgetItem* item, int step) {
    if (!item || !item->parent())
        return;
    QTreeWidgetItem* parentItem = item->parent();
    const int idx = parentItem->indexOfChild(item);

    if (kindOf(item) == Kind::Macro) {
        const int macroId = item->data(0, ROLE_MACRO_ID).toInt();
        const int newIdx = idx + step;
        if (newIdx >= 0 && newIdx < parentItem->childCount()) {
            std::optional<int> before;
            if (step < 0)
                before = parentItem->child(newIdx)->data(0, ROLE_MACRO_ID).toInt();
            else if (newIdx + 1 < parentItem->childCount())
                before = parentItem->child(newIdx + 1)->data(0, ROLE_MACRO_ID).toInt();
            moveMacro(macroId, item->data(0, ROLE_CATEGORY).toString(), before);
            return;
        }
        // past the edge: into the neighbouring category
        QTreeWidgetItem* projItem = parentItem->parent();
        const int ci = projItem->indexOfChild(parentItem) + step;
        if (ci < 0 || ci >= projItem->childCount())
            return;
        QTreeWidgetItem* next = projItem->child(ci);
        std::optional<int> before;
        if (step > 0 && next->childCount() > 0)
            before = next->child(0)->data(0, ROLE_MACRO_ID).toInt();
        moveMacro(macroId, next->data(0, ROLE_CATEGORY).toString(), before);
        return;
    }

    if (kindOf(item) == Kind::Category) {
        const QString name = item->data(0, ROLE_CATEGORY).toString();
        if (name.isEmpty())
            return;
        QStringList names;
        for (int i = 0; i < parentItem->childCount(); ++i) {
            const QString n = parentItem->child(i)->data(0, ROLE_CATEGORY).toString();
            if (!n.isEmpty())
                names << n;
        }
        const qsizetype newIdx = names.indexOf(name) + step;
        if (newIdx < 0 || newIdx >= names.size())
            return;
        QString before;
        if (step < 0)
            before = names[newIdx];
        else if (newIdx + 1 < names.size())
            before = names[newIdx + 1];
        moveCategory(name, before);
    }
}

void ProjectExplorer::afterChange(std::optional<int> selectMacro, const QString& selectCategory) {
    int projectId = 0;
    if (auto* cur = currentItem())
        projectId = cur->data(0, ROLE_PROJECT_ID).toInt();
    refresh();
    QTreeWidgetItemIterator it(this);
    for (; *it; ++it) {
        QTreeWidgetItem* item = *it;
        const bool match = selectMacro
                               ? (kindOf(item) == Kind::Macro &&
                                  item->data(0, ROLE_MACRO_ID).toInt() == *selectMacro)
                               : (kindOf(item) == Kind::Category &&
                                  item->data(0, ROLE_PROJECT_ID).toInt() == projectId &&
                                  item->data(0, ROLE_CATEGORY).toString() == selectCategory);
        if (match) {
            setCurrentItem(item);
            scrollToItem(item);
            break;
        }
    }
    emit structureChanged();
}

// ── categories ────────────────────────────────────────────────────────────────
void ProjectExplorer::newCategory(const QString& /*placeBefore*/) {
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, "New Category", "Name:", QLineEdit::Normal, {}, &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    if (m_pm.listCategories().contains(name)) {
        QMessageBox::information(this, "New Category",
                                 QString("Category '%1' already exists.").arg(name));
        return;
    }
    try {
        m_pm.addCategory(name);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "New Category", e.what());
        return;
    }
    afterChange(std::nullopt, name);
}

void ProjectExplorer::renameCategory(const QString& name) {
    bool ok = false;
    const QString newName =
        QInputDialog::getText(this, "Rename Category", "Name:", QLineEdit::Normal, name, &ok)
            .trimmed();
    if (!ok || newName.isEmpty() || newName == name)
        return;
    try {
        m_pm.renameCategory(name, newName);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Rename Category", e.what());
        return;
    }
    m_collapsed.clear();
    afterChange(std::nullopt, newName);
}

void ProjectExplorer::deleteCategory(const QString& name) {
    if (QMessageBox::question(
            this, "Delete Category",
            QString("Delete category '%1'?\nIts macros stay and become uncategorized.").arg(name),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    m_pm.deleteCategory(name);
    afterChange(std::nullopt);
}

// ── keyboard and context menu ─────────────────────────────────────────────────
void ProjectExplorer::keyPressEvent(QKeyEvent* event) {
    if (event->modifiers() == Qt::AltModifier &&
        (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down)) {
        moveBy(currentItem(), event->key() == Qt::Key_Up ? -1 : 1);
        event->accept();
        return;
    }
    QTreeWidget::keyPressEvent(event);
}

void ProjectExplorer::contextMenuEvent(QContextMenuEvent* event) {
    QTreeWidgetItem* item = itemAt(event->pos());
    if (item)
        setCurrentItem(item);
    QMenu menu(this);
    menu.addAction("New Category…", this, [this] { newCategory(); });

    if (item && kindOf(item) == Kind::Category) {
        const QString name = item->data(0, ROLE_CATEGORY).toString();
        if (!name.isEmpty()) {
            menu.addAction("Rename Category…", this, [this, name] { renameCategory(name); });
            menu.addAction("Delete Category", this, [this, name] { deleteCategory(name); });
            menu.addSeparator();
            menu.addAction("Move Up\tAlt+Up", this, [this, item] { moveBy(item, -1); });
            menu.addAction("Move Down\tAlt+Down", this, [this, item] { moveBy(item, 1); });
        }
    } else if (item && kindOf(item) == Kind::Macro) {
        const int macroId = item->data(0, ROLE_MACRO_ID).toInt();
        const QString current = item->data(0, ROLE_CATEGORY).toString();
        menu.addSeparator();
        menu.addAction("Move Up\tAlt+Up", this, [this, item] { moveBy(item, -1); });
        menu.addAction("Move Down\tAlt+Down", this, [this, item] { moveBy(item, 1); });
        QMenu* to = menu.addMenu("Move to Category");
        QStringList targets = m_pm.listCategories();
        targets << QString();
        for (const auto& cat : targets) {
            QAction* a = to->addAction(cat.isEmpty() ? QString(UNCATEGORIZED) : cat, this,
                                       [this, macroId, cat] { moveMacro(macroId, cat, {}); });
            a->setEnabled(cat != current);
        }
    }
    menu.exec(event->globalPos());
}

// ── selection ─────────────────────────────────────────────────────────────────
void ProjectExplorer::onItemClicked(QTreeWidgetItem* item, int /*column*/) {
    onCurrentItemChanged(item, nullptr);
}

void ProjectExplorer::onCurrentItemChanged(QTreeWidgetItem* current,
                                           QTreeWidgetItem* /*previous*/) {
    if (!current || m_refreshing)
        return;
    if (kindOf(current) == Kind::Macro)
        emit macroSelected(current->data(0, ROLE_MACRO_ID).toInt());
    else
        emit projectSelected(current->data(0, ROLE_PROJECT_ID).toInt());
}

} // namespace kmm
