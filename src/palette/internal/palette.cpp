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
#include "palette.h"

#include <QMetaEnum>

#include "io/buffer.h"
#include "io/file.h"
#include "serialization/zipreader.h"
#include "serialization/zipwriter.h"

#include "translation.h"
#include "mimedatautils.h"

#include "engraving/dom/actionicon.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/bracket.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/image.h"
#include "engraving/dom/imageStore.h"
#include "engraving/dom/masterscore.h"

#include "palettecell.h"
#include "palettecompat.h"

#include "log.h"

using namespace mu::palette;
using namespace mu::engraving;
using namespace muse;
using namespace muse::io;

Palette::Palette(const muse::modularity::ContextPtr& iocCtx, Type t, QObject* parent)
    : QObject(parent), muse::Contextable(iocCtx), m_type(t)
{
    static int id = 0;
    m_id = QString::number(++id);
}

Palette::~Palette()
{
    //! NOTE Prevent double free
    //! 1. Deleting by deleting children of QObject
    //! 2. Deleting by deleting share pointer
    for (PaletteCellPtr& c : m_cells) {
        if (c->parent() == this) {
            c->setParent(nullptr);
        }
    }
}

QString Palette::id() const
{
    return m_id;
}

QString Palette::translatedName() const
{
    return muse::qtrc("palette", m_name.toUtf8());
}

void Palette::retranslate()
{
    for (const PaletteCellPtr& cell : m_cells) {
        cell->retranslate();
    }
}

/// Returns palette type if it is defined or deduces it from the palette content for
/// custom palettes.
Palette::Type Palette::contentType() const
{
    Type t = type();
    if (t == Type::Unknown || t == Type::Custom) {
        t = guessType();
    }

    if (t == Type::Unknown || t == Type::Custom) {
        return Type::Clef; // if no type can be deduced, use Clef type by default
    }
    return t;
}

PaletteCellPtr Palette::insertElement(size_t idx, ElementPtr element, const QString& name, qreal mag, const QPointF& offset,
                                      const QString& tag)
{
    if (element) {
        // layout may be important for comparing cells, e.g. filtering "More" popup content
        engravingRender()->layoutItem(element.get());
    }

    PaletteCellPtr cell = std::make_shared<PaletteCell>(iocContext(), element, name, mag, offset, tag, this);

    auto cellHandler = cellHandlerByPaletteType(m_type);
    if (cellHandler) {
        cellHandler(cell);
    }

    m_cells.emplace(m_cells.begin() + idx, cell);
    return cell;
}

PaletteCellPtr Palette::insertElement(size_t idx, ElementPtr element, const muse::TranslatableString& name, qreal mag,
                                      const QPointF& offset, const QString& tag)
{
    return insertElement(idx, element, name.untranslated(), mag, offset, tag);
}

PaletteCellPtr Palette::insertActionIcon(size_t idx, ActionIconType type, double mag)
{
    auto icon = std::make_shared<ActionIcon>(paletteScoreProvider()->paletteScore()->dummy());
    icon->setActionType(type);
    return insertElement(idx, icon, icon->title().untranslated(), mag);
}

PaletteCellPtr Palette::appendElement(ElementPtr element, const QString& name, qreal mag, const QPointF& offset, const QString& tag)
{
    if (element) {
        // layout may be important for comparing cells, e.g. filtering "More" popup content
        engravingRender()->layoutItem(element.get());
    }

    PaletteCellPtr cell = std::make_shared<PaletteCell>(iocContext(), element, name, mag, offset, tag, this);

    auto cellHandler = cellHandlerByPaletteType(m_type);
    if (cellHandler) {
        cellHandler(cell);
    }

    m_cells.emplace_back(cell);
    return cell;
}

PaletteCellPtr Palette::appendElement(ElementPtr element, const muse::TranslatableString& name, qreal mag, const QPointF& offset,
                                      const QString& tag)
{
    return appendElement(element, name.untranslated(), mag, offset, tag);
}

PaletteCellPtr Palette::appendActionIcon(ActionIconType type, double mag)
{
    auto icon = std::make_shared<ActionIcon>(paletteScoreProvider()->paletteScore()->dummy());
    icon->setActionType(type);
    return appendElement(icon, icon->title().untranslated(), mag);
}

bool Palette::insertCell(size_t idx, PaletteCellPtr cell)
{
    return insertCells(idx, { cell });
}

bool Palette::insertCells(size_t idx, std::vector<PaletteCellPtr> cells)
{
    if (idx > m_cells.size()) {
        return false;
    }

    for (PaletteCellPtr& c : cells) {
        c->setParent(this);
    }

    m_cells.insert(m_cells.begin() + idx, std::make_move_iterator(cells.begin()),
                   std::make_move_iterator(cells.end()));

    return true;
}

bool Palette::removeCell(PaletteCellPtr cell)
{
    return removeCells({ cell });
}

bool Palette::removeCells(std::vector<PaletteCellPtr> cells)
{
    for (PaletteCellPtr& c : cells) {
        c->setParent(nullptr);
        m_cells.erase(std::remove(m_cells.begin(), m_cells.end(), c), m_cells.end());
    }

    return true;
}

PaletteCellPtr Palette::takeCell(size_t idx)
{
    std::vector<PaletteCellPtr> cells = takeCells(idx, 1);
    return !cells.empty() ? cells.front() : nullptr;
}

std::vector<PaletteCellPtr> Palette::takeCells(size_t idx, size_t count)
{
    std::vector<PaletteCellPtr> removedCells;
    removedCells.reserve(count);

    if (idx + count > m_cells.size()) {
        return removedCells;
    }

    auto removeBegin = m_cells.begin() + idx;
    auto removeEnd = removeBegin + count;

    removedCells.insert(removedCells.end(), std::make_move_iterator(removeBegin), std::make_move_iterator(removeEnd));
    m_cells.erase(removeBegin, removeEnd);

    for (PaletteCellPtr& c : removedCells) {
        c->setParent(nullptr);
    }

    return removedCells;
}

// Helper function to compare two Elements
static bool isEquivalent(const EngravingItem& e1, const EngravingItem& e2)
{
    return e1.type() == e2.type()
           && e1.subtype() == e2.subtype()
           && e1.mimeData() == e2.mimeData();
}

int Palette::indexOfCell(const PaletteCell& cell, bool matchName) const
{
    const EngravingItem* el = cell.element.get();
    if (!el) {
        return -1;
    }

    for (size_t i = 0; i < m_cells.size(); ++i) {
        const PaletteCell& localCell = *m_cells[i];
        if (matchName && localCell.name != cell.name) {
            continue;
        }

        const EngravingItem* exElement = localCell.element.get();
        if (exElement && !isEquivalent(*exElement, *el)) {
            continue;
        }

        if (localCell.drawStaff != cell.drawStaff
            || localCell.xoffset != cell.xoffset
            || localCell.yoffset != cell.yoffset
            || localCell.mag != cell.mag
            || localCell.readOnly != cell.readOnly
            || localCell.visible != cell.visible
            || localCell.custom != cell.custom
            ) {
            continue;
        }

        return int(i);
    }

    return -1;
}

QSize Palette::scaledGridSize() const
{
    return gridSize() * configuration()->paletteScaling();
}

bool Palette::read(XmlReader& e, bool pasteMode)
{
    m_name = e.attribute("name");
    m_type = Type::Unknown;
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "gridWidth") {
            m_gridSize.setWidth(e.readDouble());
        } else if (tag == "gridHeight") {
            m_gridSize.setHeight(e.readDouble());
        } else if (tag == "mag") {
            m_mag = e.readDouble();
        } else if (tag == "grid") {
            m_drawGrid = e.readInt();
        } else if (tag == "yoffset") {
            m_yOffset = e.readDouble();
        } else if (tag == "drumPalette") { // obsolete
            e.skipCurrentElement();
        } else if (tag == "type") {
            ByteArray ba = e.readText().toAscii();
            bool ok = true;
            const int t = QMetaEnum::fromType<Type>().keyToValue(ba.constChar(), &ok);
            if (ok) {
                m_type = Type(t);
            }
        } else if (tag == "visible") {
            m_isVisible = e.readBool();
        } else if (pasteMode && tag == "expanded") {
            m_isExpanded = e.readBool();
        } else if (tag == "editable") {
            m_isEditable = e.readBool();
        } else if (tag == "Cell") {
            PaletteCellPtr cell = std::make_shared<PaletteCell>(iocContext(), this);
            if (!cell->read(e, pasteMode)) {
                continue;
            }

            auto cellHandler = cellHandlerByPaletteType(m_type);
            if (cellHandler) {
                cellHandler(cell);
            }

            m_cells.push_back(cell);
        } else {
            e.unknown();
        }
    }
    // (from old palette): make sure hgrid and vgrid are not 0, we divide by them later
    if (m_gridSize.width() <= 0) {
        m_gridSize.setWidth(28);
    }
    if (m_gridSize.height() <= 0) {
        m_gridSize.setHeight(28);
    }

    if (m_type == Type::Unknown) {
        m_type = guessType();
    }

    PaletteCompat::removeOldItemsIfNeeded(*this);
    PaletteCompat::addNewItemsIfNeeded(*this, paletteScoreProvider()->paletteScore());

    return true;
}

QByteArray Palette::toMimeData() const
{
    return ::toMimeData(this);
}

void Palette::write(XmlWriter& xml, bool pasteMode) const
{
    xml.startElement("Palette", { { "name", m_name } });
    xml.tag("type", QMetaEnum::fromType<Type>().valueToKey(int(m_type)));
    xml.tag("gridWidth", m_gridSize.width());
    xml.tag("gridHeight", m_gridSize.height());
    xml.tag("mag", m_mag);
    if (m_drawGrid) {
        xml.tag("grid", m_drawGrid);
    }

    if (!RealIsNull(m_yOffset)) {
        xml.tag("yoffset", m_yOffset);
    }

    xml.tag("visible", m_isVisible, true);
    xml.tag("editable", m_isEditable, true);

    if (pasteMode) {
        xml.tag("expanded", m_isExpanded, false);
    }

    for (const PaletteCellPtr& cell : m_cells) {
        if (!cell) { // from old palette, not sure if it is still needed
            xml.tag("Cell");
            continue;
        }
        cell->write(xml, pasteMode);
    }
    xml.endElement();
}

PalettePtr Palette::fromMimeData(const QByteArray& data, const muse::modularity::ContextPtr& iocCtx)
{
    return ::fromMimeData<Palette>(data, "Palette", iocCtx);
}

bool Palette::readFromFile(const QString& p)
{
    QString path(p);
    if (!path.endsWith(".mpal", Qt::CaseInsensitive)) {
        path += ".mpal";
    }

    ZipReader f(path);
    if (!f.exists()) {
        LOGD("palette <%s> not found", qPrintable(path));
        return false;
    }
    m_cells.clear();

    ByteArray ba = f.fileData("META-INF/container.xml");

    XmlReader e(ba);
    // extract first rootfile
    QString rootfile;
    std::vector<std::string> images;
    while (e.readNextStartElement()) {
        if (e.name() != "container") {
            e.unknown();
            break;
        }
        while (e.readNextStartElement()) {
            if (e.name() != "rootfiles") {
                e.unknown();
                break;
            }
            while (e.readNextStartElement()) {
                const AsciiStringView tag(e.name());

                if (tag == "rootfile") {
                    if (rootfile.isEmpty()) {
                        rootfile = e.attribute("full-path");
                    }
                    e.readNext();
                } else if (tag == "file") {
                    images.push_back(e.readAsciiText().ascii());
                } else {
                    e.unknown();
                }
            }
        }
    }
    //
    // load images
    //
    for (const std::string& s : images) {
        imageStore.add(s, f.fileData(s));
    }

    if (rootfile.isEmpty()) {
        LOGD("can't find rootfile in: %s", qPrintable(path));
        return false;
    }

    ba = f.fileData(rootfile.toStdString());
    e.setData(ba);
    while (e.readNextStartElement()) {
        if (e.name() == "museScore") {
            QString version = e.attribute("version");
            QStringList sl = version.split('.');
            int mscVersion = sl[0].toInt() * 100 + sl[1].toInt();
            paletteScoreProvider()->paletteScore()->setMscVersion(mscVersion);

            while (e.readNextStartElement()) {
                if (e.name() == "Palette") {
                    read(e, false);
                } else {
                    e.unknown();
                }
            }
        } else {
            e.unknown();
        }
    }
    return true;
}

bool Palette::writeToFile(const QString& p) const
{
    std::set<ImageStoreItem*> images;
    for (const PaletteCellPtr& cell : m_cells) {
        if (!cell || !cell->element || !cell->element->isImage()) {
            continue;
        }
        images.insert(toImage(cell->element.get())->storeItem());
    }

    QString path(p);
    if (!path.endsWith(".mpal", Qt::CaseInsensitive)) {
        path += ".mpal";
    }

    auto zipBuf = Buffer::opened(IODevice::WriteOnly);
    ZipWriter f(&zipBuf);
    if (f.hasError()) {
        showWritingPaletteError(path);
        return false;
    }

    auto cbuf = Buffer::opened(IODevice::ReadWrite);
    XmlWriter xml(&cbuf);
    xml.startDocument();
    xml.startElement("container");
    xml.startElement("rootfiles");
    xml.startElement("rootfile", { { "full-path", "palette.xml" } });
    xml.endElement();
    for (const ImageStoreItem* ip : images) {
        std::string ipath = "Pictures/" + ip->hashName();
        xml.tag("file", ipath);
    }
    xml.endElement();
    xml.endElement();
    xml.flush();
    cbuf.seek(0);
    //f.addDirectory("META-INF");
    //f.addDirectory("Pictures");
    f.addFile("META-INF/container.xml", cbuf.data());

    // save images
    for (const ImageStoreItem* ip : images) {
        std::string ipath = "Pictures/" + ip->hashName();
        f.addFile(ipath, ip->buffer());
    }
    {
        Buffer cbuf1 = Buffer::opened(IODevice::ReadWrite);
        XmlWriter xml1(&cbuf1);
        xml1.startDocument();
        xml1.startElement("museScore", { { "version", Constants::MSC_VERSION_STR } });
        write(xml1, false);
        xml1.endElement();
        xml1.flush();
        cbuf1.close();
        f.addFile("palette.xml", cbuf1.data());
    }
    f.close();
    if (f.hasError()) {
        showWritingPaletteError(path);
        return false;
    }

    if (!File::writeFile(path, zipBuf.data())) {
        showWritingPaletteError(path);
        return false;
    }

    File::setPermissionsAllowedForAll(path);
    return true;
}

void Palette::showWritingPaletteError(const QString& path) const
{
    std::string title = muse::trc("palette", "Writing palette file");
    std::string message = muse::qtrc("palette", "Writing palette file\n%1\nfailed.").arg(path).toStdString();
    interactive()->error(title, message);
}

Palette::Type Palette::guessType() const
{
    if (m_cells.empty()) {
        return Type::Custom;
    }

    const EngravingItem* e = nullptr;
    for (const PaletteCellPtr& cell : m_cells) {
        if (cell->element) {
            e = cell->element.get();
            break;
        }
    }

    if (!e) {
        return Type::Custom;
    }

    switch (e->type()) {
    case ElementType::CLEF:
        return Type::Clef;
    case ElementType::KEYSIG:
        return Type::KeySig;
    case ElementType::TIMESIG:
        return Type::TimeSig;
    case ElementType::BRACKET:
    case ElementType::BRACKET_ITEM:
        return Type::Bracket;
    case ElementType::ACCIDENTAL:
        return Type::Accidental;
    case ElementType::ARTICULATION:
    case ElementType::BEND:
        return toArticulation(e)->isOrnament() ? Type::Ornament : Type::Articulation;
    case ElementType::FERMATA:
        return Type::Articulation;
    case ElementType::BREATH:
        return Type::Breath;
    case ElementType::NOTEHEAD:
        return Type::NoteHead;
    case ElementType::BAR_LINE:
        return Type::BarLine;
    case ElementType::ARPEGGIO:
    case ElementType::CHORD_BRACKET:
    case ElementType::GLISSANDO:
        return Type::Arpeggio;
    case ElementType::TREMOLO_SINGLECHORD:
    case ElementType::TREMOLO_TWOCHORD:
        return Type::Tremolo;
    case ElementType::TEMPO_TEXT:
        return Type::Tempo;
    case ElementType::DYNAMIC:
        return Type::Dynamic;
    case ElementType::FINGERING:
        return Type::Fingering;
    case ElementType::MARKER:
    case ElementType::JUMP:
    case ElementType::MEASURE_REPEAT:
        return Type::Repeat;
    case ElementType::FRET_DIAGRAM:
        return Type::FretboardDiagram;
    case ElementType::BAGPIPE_EMBELLISHMENT:
        return Type::BagpipeEmbellishment;
    case ElementType::LAYOUT_BREAK:
    case ElementType::SPACER:
        return Type::Layout;
    case ElementType::SYMBOL:
        return Type::Accordion;
    case ElementType::HARP_DIAGRAM:
        return Type::Harp;
    case ElementType::STRING_TUNINGS:
        return Type::StringTunings;
    case ElementType::PARENTHESIS:
        return Type::Parenthesis;
    case ElementType::ACTION_ICON: {
        const ActionIcon* action = toActionIcon(e);
        ActionIconType actionType = action->actionType();

        static const std::set<ActionIconType> beamTypes = {
            ActionIconType::BEAM_AUTO,
            ActionIconType::BEAM_NONE,
            ActionIconType::BEAM_BREAK_LEFT,
            ActionIconType::BEAM_BREAK_INNER_8TH,
            ActionIconType::BEAM_BREAK_INNER_16TH,
            ActionIconType::BEAM_JOIN,
            ActionIconType::BEAM_FEATHERED_DECELERATE,
            ActionIconType::BEAM_FEATHERED_ACCELERATE
        };

        static const std::set<ActionIconType> graceTypes = {
            ActionIconType::ACCIACCATURA,
            ActionIconType::APPOGGIATURA,
            ActionIconType::GRACE4,
            ActionIconType::GRACE16,
            ActionIconType::GRACE32,
            ActionIconType::GRACE8_AFTER,
            ActionIconType::GRACE16_AFTER,
            ActionIconType::GRACE32_AFTER
        };

        static const std::set<ActionIconType> layoutTypes = {
            ActionIconType::VFRAME,
            ActionIconType::HFRAME,
            ActionIconType::TFRAME,
            ActionIconType::FFRAME,
            ActionIconType::STAFF_TYPE_CHANGE,
            ActionIconType::MEASURE
        };

        if (beamTypes.contains(actionType)) {
            return Type::Beam;
        }
        if (graceTypes.contains(actionType)) {
            return Type::GraceNote;
        }
        if (layoutTypes.contains(actionType)) {
            return Type::Layout;
        }
        return Type::Custom;
    }
    default: {
        if (e->isSpanner()) {
            return Type::Line;
        }
        if (e->isTextBase()) {
            return Type::Text;
        }
    }
    }

    return Type::Custom;
}

ElementType Palette::parenthesisTargetTypeForPaletteType(Type type)
{
    switch (type) {
    case Type::NoteHead:
        return ElementType::NOTE;
    case Type::Accidental:
        return ElementType::ACCIDENTAL;
    case Type::Clef:
        return ElementType::CLEF;
    case Type::KeySig:
        return ElementType::KEYSIG;
    case Type::TimeSig:
        return ElementType::TIMESIG;
    case Type::Articulation:
        return ElementType::ARTICULATION;
    case Type::Ornament:
        return ElementType::ORNAMENT;
    case Type::Breath:
        return ElementType::FERMATA;
    case Type::BarLine:
        return ElementType::BAR_LINE;
    case Type::Dynamic:
        return ElementType::DYNAMIC;
    default:
        return ElementType::INVALID;
    }
}

std::function<void(PaletteCellPtr)> Palette::cellHandlerByPaletteType(const Palette::Type& type) const
{
    switch (type) {
    case Type::Bracket:
        return [](PaletteCellPtr cellPtr) {
            if (!cellPtr || !cellPtr->element || !cellPtr->element.get()->isBracket()) {
                return;
            }

            Bracket* bracket = toBracket(cellPtr->element.get());

            if (bracket->bracketType() == BracketType::BRACE) {
                bracket->setStaffSpan(0, 1);
                cellPtr->mag = 1.2;
            }
        };
    default:
        return nullptr;
    }
}
