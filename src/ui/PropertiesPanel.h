// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStringList>
#include <QTextEdit>
#include <QWidget>

namespace kmm {

/// Right panel: macro name, category, description, timestamps.
class PropertiesPanel : public QWidget {
    Q_OBJECT
  public:
    explicit PropertiesPanel(QWidget* parent = nullptr);

    void setMacro(const QString& name, const QString& category, const QString& description,
                  const QString& version, const QString& createdAt, const QString& modifiedAt);

    void setCategories(const QStringList& categories);
    /// Lowest FreeDi version the macro needs (manifest field min_freedi); empty for any.
    void setMinFreedi(const QString& minFreedi);
    void clear();

    QString category() const;
    QString description() const;

  signals:
    void metadataChanged(const QString& category, const QString& description);
    void minFreediChanged(const QString& minFreedi);

  private slots:
    void onCategoryChanged();
    void onEditDescriptionClicked();

  private:
    QLabel* m_nameLabel;
    QComboBox* m_categoryCombo;
    QTextEdit* m_descriptionEdit;
    QPushButton* m_editDescriptionButton;
    QLabel* m_versionLabel;
    QLabel* m_createdLabel;
    QLabel* m_modifiedLabel;
    QLineEdit* m_minFreediEdit;
    QString m_shownCategory; ///< category as last loaded or emitted
    QString m_shownMinFreedi;
    bool m_blockSignals{false};
};

} // namespace kmm
