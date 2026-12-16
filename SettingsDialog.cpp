#include "SettingsDialog.h"
#include "AppSettings.h"
#include <QSpinBox>
#include <QLineEdit>
#include <QLabel>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QDialogButtonBox>

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Settings"));
    const AppSettings& cfg = AppSettings::instance();

    m_interval = new QSpinBox(this);
    m_interval->setRange(50, 60000);
    m_interval->setSingleStep(50);
    m_interval->setSuffix(tr(" ms"));
    m_interval->setValue(cfg.pollIntervalMs());

    m_maxLines = new QSpinBox(this);
    m_maxLines->setRange(100, 5000000);
    m_maxLines->setSingleStep(10000);
    m_maxLines->setValue(cfg.maxLines());

    m_tailKb = new QSpinBox(this);
    m_tailKb->setRange(0, 100000000);
    m_tailKb->setSingleStep(256);
    m_tailKb->setSuffix(tr(" KB"));
    m_tailKb->setSpecialValueText(tr("Entire file"));
    m_tailKb->setValue(cfg.initialTailKb());

    m_filter = new QLineEdit(cfg.nameFilter(), this);
    m_filter->setPlaceholderText("* (all files), or e.g. *.log *.txt");

    auto* form = new QFormLayout;
    form->addRow(tr("Poll interval:"), m_interval);
    form->addRow(tr("Maximum lines kept:"), m_maxLines);
    form->addRow(tr("Initial load of large files:"), m_tailKb);
    form->addRow(tr("Auto-Load file filter:"), m_filter);

    auto* note = new QLabel(tr("Saving reloads the current source so the settings take effect."), this);
    note->setWordWrap(true);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(note);
    layout->addWidget(buttons);
}

void SettingsDialog::accept() {
    AppSettings& cfg = AppSettings::instance();
    cfg.setPollIntervalMs(m_interval->value());
    cfg.setMaxLines(m_maxLines->value());
    cfg.setInitialTailKb(m_tailKb->value());
    cfg.setNameFilter(m_filter->text());
    QDialog::accept();
}
