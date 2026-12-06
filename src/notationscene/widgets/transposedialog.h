/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "ui/view/widgetdialog.h"

#include "ui_transposedialog.h"

#include "modularity/ioc.h"
#include "project/iprojectsession.h"

#include "notation/notationtypes.h"

namespace mu::notation {
struct TransposeDialogState {
    bool chromaticChecked = true;
    bool transposeByKeyChecked = true;
    bool closestKeyChecked = true;
    bool upKeyChecked = false;
    bool upIntervalChecked = true;
    int chromaticIntervalIdx = 0;
    bool upDiatonicChecked = true;
    int diatonicIntervalIdx = 0;
    bool keepDegreeAlterationsChecked = true;
    bool needTransposeKeysChecked = true;
    bool needTransposeChordNamesChecked = true;
    int needTransposeDoubleSharpsFlatsIdx = 1;
};

class TransposeDialog : public muse::ui::WidgetDialog, private Ui::TransposeDialogBase
{
    Q_OBJECT

    muse::ContextInject<project::IProjectSession> context = { this };

public:

    TransposeDialog(QWidget* parent = 0);

    void componentComplete() override;

private slots:
    void transposeByKeyToggled(bool);
    void transposeByIntervalToggled(bool);
    void chromaticBoxToggled(bool val);
    void diatonicBoxToggled(bool val);
    void apply();

private:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;

    INotationPtr notation() const;
    INotationSelectionPtr selection() const;
    INotationInteractionPtr interaction() const;

    void setEnableTransposeKeys(bool val);
    void setEnableTransposeToKey(bool val);
    void setEnableTransposeChordNames(bool val);
    bool getTransposeKeys() const;
    bool getTransposeChordNames() const;
    Key selectionKey() const;
    Key transposeKey() const;
    int transposeInterval() const;
    TransposeDirection direction() const;
    TransposeMode mode() const;

    bool useDoubleSharpsFlats() const;

    static TransposeDialogState& previousState();
    void saveState();
    void restorePreviousState();

    bool m_allSelected = false;
};
}
