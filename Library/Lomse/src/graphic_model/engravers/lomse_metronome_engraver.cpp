//---------------------------------------------------------------------------------------
// This file is part of the Lomse library.
// Copyright (c) 2010-present, Lomse Developers
//
// Licensed under the MIT license.
//
// See LICENSE and NOTICE.md files in the root directory of this source tree.
//---------------------------------------------------------------------------------------

#include "lomse_metronome_engraver.h"

#include "lomse_glyphs.h"
#include "lomse_shapes.h"
#include "lomse_score_meter.h"
#include "lomse_internal_model.h"
#include "lomse_text_engraver.h"
#include "lomse_shape_text.h"
#include "lomse_logger.h"
#include "lomse_vertical_profile.h"

using namespace std;

namespace lomse
{

//---------------------------------------------------------------------------------------
// MetronomeMarkEngraver implementation
//---------------------------------------------------------------------------------------
MetronomeMarkEngraver::MetronomeMarkEngraver(const EngraverContext& ctx)
    : AuxObjEngraver(ctx)
    , m_pMainShape(nullptr)
    , m_fontSize(0.0)
    , m_pCreatorImo(nullptr)
    , m_xShift(0.0f)
{
}

//---------------------------------------------------------------------------------------
//ConPianist: the metronome mark goes above the shapes already engraved at its place (a
//fingering, a high note, a slur; the metronome marks are engraved after them, see the
//engraving order in lomse_system_layouter.cpp). Before, it stood at a fixed height and
//was drawn over them. Where nothing is in its way, it stays where it was.
static GmoShape* conpianist_metronome_above_shapes(GmoShape* pShape,
                                                   VerticalProfile* pVProfile,
                                                   int idxStaff, LUnits space)
{
    if (!pShape || !pVProfile)
        return pShape;

    std::pair<LUnits, GmoShape*> minValue =
                    pVProfile->get_min_for(pShape->get_left(), pShape->get_right(),
                                           idxStaff);
    if (minValue.second && minValue.first - space < pShape->get_bottom())
        pShape->shift_origin(USize(0.0f, minValue.first - space - pShape->get_bottom()));

    return pShape;
}

//---------------------------------------------------------------------------------------
GmoShape* MetronomeMarkEngraver::create_shape(ImoMetronomeMark* pImo, UPoint uPos,
                                              Color color)
{
    ImoStyle* pStyle = m_pMeter->get_style_info("Metronome marks");
    m_fontSize = pStyle->font_size() * 1.5f;
    m_pCreatorImo = pImo;
    m_uPos = uPos;
    //ConPianist fork: the vertical position given in the score (default-y relative to
    //the top line, see the analyser); without it, two spaces above the top line
    if (pImo->get_user_ref_point_y() != 0.0f || pImo->get_user_location_y() != 0.0f)
        m_uPos.y += m_pMeter->tenths_to_logical(pImo->get_user_ref_point_y())
                    + m_pMeter->tenths_to_logical(pImo->get_user_location_y());
    else
        m_uPos.y -= m_pMeter->tenths_to_logical(20.0f, m_iInstr, m_iStaff);
    //ConPianist fork: the horizontal position given in the score (see the analyser)
    m_xShift = m_pMeter->tenths_to_logical(pImo->get_user_ref_point_x())
               + m_pMeter->tenths_to_logical(pImo->get_user_location_x());
    m_uPos.x += m_xShift;
    m_color = color;

    create_main_container_shape();
    int markType = pImo->get_mark_type();
    GmoShape* pShape = nullptr;
    switch(markType)
    {
        case ImoMetronomeMark::k_note_value:
            pShape = create_shape_note_value();
            break;
        case ImoMetronomeMark::k_note_note:
            pShape = create_shape_note_note();
            break;
        case ImoMetronomeMark::k_value:
            pShape = create_shape_mm_value();
            break;
        default:
        {
            stringstream msg;
            msg << "[MetronomeMarkEngraver::create_shape] invalid mark type " <<
                   markType ;
            LOMSE_LOG_ERROR(msg.str());
            pShape = create_shape_note_value();
        }
    }

    return conpianist_metronome_above_shapes(pShape, m_pVProfile, m_idxStaff,
                        m_pMeter->tenths_to_logical(5.0f, m_iInstr, m_iStaff));
}

//---------------------------------------------------------------------------------------
// 'm.m. = value'
GmoShape* MetronomeMarkEngraver::create_shape_mm_value()
{
    int ticksPerMinute = m_pCreatorImo->get_ticks_per_minute();
    bool fParenthesis = m_pCreatorImo->has_parenthesis();

    stringstream msg;
    msg << (fParenthesis ? "(" : "") << "M.M. = " << ticksPerMinute << (fParenthesis ? ")" : "");
    create_text_shape(msg.str());
    return m_pMainShape;
}

//---------------------------------------------------------------------------------------
// 'note_symbol = note_symbol'
GmoShape* MetronomeMarkEngraver::create_shape_note_note()
{
    int leftNoteType = m_pCreatorImo->get_left_note_type();
    int leftDots = m_pCreatorImo->get_left_dots();
    int rightNoteType = m_pCreatorImo->get_right_note_type();
    int rightDots = m_pCreatorImo->get_right_dots();
    bool fParenthesis = m_pCreatorImo->has_parenthesis();

    if (fParenthesis)
        create_text_shape("(");
    create_symbol_shape(leftNoteType, leftDots);
    create_text_shape(" = ");
    create_symbol_shape(rightNoteType, rightDots);
    if (fParenthesis)
        create_text_shape(")");
    return m_pMainShape;
}

//---------------------------------------------------------------------------------------
// 'note_symbol = value'
GmoShape* MetronomeMarkEngraver::create_shape_note_value()
{
    int ticksPerMinute = m_pCreatorImo->get_ticks_per_minute();
    int leftNoteType = m_pCreatorImo->get_left_note_type();
    int leftDots = m_pCreatorImo->get_left_dots();
    bool fParenthesis = m_pCreatorImo->has_parenthesis();

    if (fParenthesis)
        create_text_shape("(");
    create_symbol_shape(leftNoteType, leftDots);
    stringstream msg;
    msg << " = " << ticksPerMinute << (fParenthesis ? ")" : "");
    create_text_shape(msg.str());
    return m_pMainShape;
}

//---------------------------------------------------------------------------------------
void MetronomeMarkEngraver::create_main_container_shape()
{
    ShapeId idx = 0;
    m_pMainShape = LOMSE_NEW GmoShapeMetronomeMark(m_pCreatorImo, idx, m_uPos,
                                                   m_color, m_libraryScope);
}

//---------------------------------------------------------------------------------------
void MetronomeMarkEngraver::create_text_shape(const string& text)
{
    LUnits y = m_uPos.y + m_pMeter->tenths_to_logical(2.0f, m_iInstr, m_iStaff);
    //ConPianist fork: the text engraver adds the vertical position of the creator again
    y -= m_pMeter->tenths_to_logical(m_pCreatorImo->get_user_ref_point_y())
         + m_pMeter->tenths_to_logical(m_pCreatorImo->get_user_location_y());
    ImoStyle* pStyle = m_pMeter->get_style_info("Metronome marks");
    TextEngraver engr(m_libraryScope, m_pMeter, text, "", pStyle,
                      TextEngraver::k_class_metronome_text);
    //(the text engraver adds the horizontal position of the creator again)
    GmoShape* pShape = engr.create_shape(m_pCreatorImo, 0, m_uPos.x - m_xShift, y);
	m_pMainShape->add(pShape);
    m_uPos.x += pShape->get_width();
}

//---------------------------------------------------------------------------------------
void MetronomeMarkEngraver::create_symbol_shape(int noteType, int dots)
{
    int iGlyph = select_glyph(noteType);
    Tenths yOffset = m_libraryScope.get_glyphs_table()->glyph_offset(iGlyph);
    LUnits y = m_uPos.y + m_pMeter->tenths_to_logical(yOffset, m_iInstr, m_iStaff);
    ShapeId idx = 0;
    GmoShape* pShape = LOMSE_NEW GmoShapeMetronomeGlyph(m_pCreatorImo, idx, iGlyph,
                                               UPoint(m_uPos.x, y), m_color,
                                               m_libraryScope, m_fontSize);
	m_pMainShape->add(pShape);
    m_uPos.x += pShape->get_width();

    if (dots > 0)
    {
        LUnits space = m_pMeter->tenths_to_logical(2.0, m_iInstr, m_iStaff);
        for (; dots > 0; dots--)
        {
            m_uPos.x += space;
            pShape = LOMSE_NEW GmoShapeMetronomeGlyph(m_pCreatorImo, idx,
                                               k_glyph_metronome_augmentation_dot,
                                               m_uPos, m_color,
                                               m_libraryScope, m_fontSize);
            m_pMainShape->add(pShape);
            m_uPos.x += pShape->get_width();
        }
    }
}

//---------------------------------------------------------------------------------------
int MetronomeMarkEngraver::select_glyph(int noteType)
{
    switch (noteType)
	{
        case k_longa:
            return k_glyph_small_longa_note;
        case k_whole:
            return k_glyph_small_whole_note;
        case k_half:
            return k_glyph_small_half_note;
        case k_quarter:
            return k_glyph_small_quarter_note;
        case k_eighth:
            return k_glyph_small_eighth_note;
        case k_16th:
            return k_glyph_small_16th_note;
        case k_32nd:
            return k_glyph_small_32nd_note;
        case k_64th:
            return k_glyph_small_64th_note;
        case k_128th:
            return k_glyph_small_128th_note;
        case k_256th:
            return k_glyph_small_256th_note;
        default:
        {
            LOMSE_LOG_ERROR(
                "[MetronomeMarkEngraver::select_glyph] invalid note type %d", noteType);
            return k_glyph_error;
        }
    }
}


}  //namespace lomse
