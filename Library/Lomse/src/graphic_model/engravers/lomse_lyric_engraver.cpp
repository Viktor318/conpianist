//---------------------------------------------------------------------------------------
// This file is part of the Lomse library.
// Copyright (c) 2010-present, Lomse Developers
//
// Licensed under the MIT license.
//
// See LICENSE and NOTICE.md files in the root directory of this source tree.
//---------------------------------------------------------------------------------------

#include "lomse_lyric_engraver.h"

#include "lomse_glyphs.h"
#include "lomse_score_meter.h"
#include "lomse_engraving_options.h"
#include "lomse_im_note.h"
#include "lomse_shape_note.h"
#include "lomse_shape_line.h"
#include "lomse_internal_model.h"
#include "lomse_calligrapher.h"
#include "lomse_gm_basic.h"
#include "lomse_shape_text.h"
#include "lomse_instrument_engraver.h"
#include "lomse_vertical_profile.h"
#include "lomse_text_engraver.h"

#include <cmath>        // fabs


namespace lomse
{

//=======================================================================================
// LyricEngraver implementation
//=======================================================================================
LyricEngraver::LyricEngraver(LibraryScope& libraryScope, ScoreMeter* pScoreMeter,
                             InstrumentEngraver* pInstrEngrv)
    : AuxRelObjEngraver(libraryScope, pScoreMeter)
    , m_pLyricsShape(nullptr)
    , m_pInstrEngrv(pInstrEngrv)
    , m_fLyricAbove(false)
    , m_numShapes(0)
    , m_uStaffTop(0.0f)
    , m_uStaffLeft(0.0f)
    , m_uStaffRight(0.0f)
    , m_fontAscender(0.0f)
    , m_fontDescender(0.0f)
    , m_fontHeight(0.0f)
    , m_fontBase(0.0f)
{
}

//---------------------------------------------------------------------------------------
LyricEngraver::~LyricEngraver()
{
}

//---------------------------------------------------------------------------------------
void LyricEngraver::set_start_staffobj(ImoAuxRelObj* pARO, const AuxObjContext& aoc)
{
    m_iInstr = aoc.iInstr;
    m_iStaff = aoc.iStaff;
    m_idxStaff = aoc.idxStaff;

    ImoLyric* pLyric = dynamic_cast<ImoLyric*>(pARO);
    m_lyrics.push_back( make_pair(pLyric, aoc.pStaffObjShape) );

    ShapeBoxInfo* pInfo =
            LOMSE_NEW ShapeBoxInfo(nullptr, aoc.iCol, aoc.iInstr, aoc.iStaff, aoc.idxStaff);
    m_shapesInfo.push_back(pInfo);
}

//---------------------------------------------------------------------------------------
void LyricEngraver::set_middle_staffobj(ImoAuxRelObj* pARO, const AuxObjContext& aoc)
{
    ImoLyric* pLyric = dynamic_cast<ImoLyric*>(pARO);
    m_lyrics.push_back( make_pair(pLyric, aoc.pStaffObjShape) );

    ShapeBoxInfo* pInfo =
            LOMSE_NEW ShapeBoxInfo(nullptr, aoc.iCol, aoc.iInstr, aoc.iStaff, aoc.idxStaff);
    m_shapesInfo.push_back(pInfo);
}

//---------------------------------------------------------------------------------------
void LyricEngraver::set_end_staffobj(ImoAuxRelObj* pARO, const AuxObjContext& aoc)
{
    ImoLyric* pLyric = static_cast<ImoLyric*>(pARO);
    m_lyrics.push_back( make_pair(pLyric, aoc.pStaffObjShape) );

    ShapeBoxInfo* pInfo =
            LOMSE_NEW ShapeBoxInfo(nullptr, aoc.iCol, aoc.iInstr, aoc.iStaff, aoc.idxStaff);
    m_shapesInfo.push_back(pInfo);
}

//---------------------------------------------------------------------------------------
int LyricEngraver::create_shapes(const RelObjEngravingContext& ctx)
{
    //Create the shapes for one system

    m_color = ctx.color;
    m_uStaffLeft = ctx.xStaffLeft;
    m_uStaffRight = ctx.xStaffRight;
    m_uStaffTop = ctx.yStaffTop;
    m_pVProfile = ctx.pVProfile;
    m_pShapeOfStaffObj = ctx.pShapeOfStaffObj;
    m_barlines = ctx.barlines;

    //ConPianist fork: a lyrics line that goes on in the next system may have no syllable
    //in this system. There is nothing to engrave then (and front() on the empty list
    //is not allowed)
    if (m_lyrics.empty())
        return 0;

    //get xLeft and xRight for first and last notes
    LUnits xLeft = m_uStaffLeft;
    pair<ImoLyric*, GmoShape*>& item1 = m_lyrics.front();
    GmoShapeNote* pShape = static_cast<GmoShapeNote*>(item1.second);
    xLeft = max(xLeft, pShape->get_left());

    LUnits xRight = m_uStaffRight;
    pair<ImoLyric*, GmoShape*>& item2 = m_lyrics.back();
    pShape = static_cast<GmoShapeNote*>(item2.second);
    xRight = min(xRight, pShape->get_right());

    //create shapes
    size_t numLyrics = m_lyrics.size();
    m_syllablesLeft.assign(numLyrics, 0.0f);
    m_syllablesRight.assign(numLyrics, 0.0f);
    m_hyphens.assign(numLyrics, nullptr);
    int i = 0;
    list< pair<ImoLyric*, GmoShape*> >::iterator it;
    for(it=m_lyrics.begin(); it != m_lyrics.end(); ++it, ++i)
	{
        ImoLyric* pLyric = static_cast<ImoLyric*>(it->first);
        GmoShapeNote* pNoteShape = static_cast<GmoShapeNote*>(it->second);

        GmoShapeNote* pNextNoteShape = nullptr;
        list< pair<ImoLyric*, GmoShape*> >::iterator nextIt = it;
        ++nextIt;
        if (nextIt != m_lyrics.end())
            pNextNoteShape = static_cast<GmoShapeNote*>(nextIt->second);

        create_shape(i, pNoteShape, pLyric, pNextNoteShape, xLeft, xRight);
    }
    place_hyphens();

    int ret = int(m_lyrics.size());
    m_numShapes += ret;

    return ret;
};

//---------------------------------------------------------------------------------------
void LyricEngraver::prepare_for_next_system()
{
    //AWARE: m_shapesInfo cannot be cleared at end of LyricEngraver::create_shapes()
    //       as it has to be used in SystemLayouter::add_lyrics_shapes_to_model(). Thus
    //       it will be cleared here and this method will be invoked by
    //       SystemLayouter::add_lyrics_shapes_to_model() when appropriate.
    m_lyrics.clear();
    m_shapesInfo.clear();
}

//---------------------------------------------------------------------------------------
void LyricEngraver::create_shape(int iNote, GmoShapeNote* pNoteShape, ImoLyric* pLyric,
                                 GmoShapeNote* pNextNoteShape, LUnits xLeft, LUnits xRight)
{
    LUnits xNote = pNoteShape->get_left();
    LUnits xCur = xNote;

    //measure the font
    measure_text_height(pLyric);

    //determine yPos (the base line of the lyrics text)
    int lineNum = pLyric->get_number();
    LUnits uPrevLine = tenths_to_logical(LOMSE_LYRICS_LINES_EXTRA_SPACE);
    LUnits uDistance = (lineNum == 1 ? tenths_to_logical(LOMSE_LYRICS_SPACE_TO_MUSIC)
                                     : uPrevLine);
    LUnits yPos = 0.0f;     //yPos is the bottom line of the lyrics text
	if (pLyric->get_placement() == k_placement_above)
    {
        yPos = m_uStaffTop - uDistance;
        LUnits yMin = m_pVProfile->get_min_for(xLeft, xRight, m_idxStaff).first
                      - uDistance;
        yPos = min(yPos, yMin);
        yPos -= (m_fontHeight - m_fontBase);
    }
    else
    {
        yPos = m_uStaffTop + tenths_to_logical(40.0f) + uDistance;
        LUnits yMax = m_pVProfile->get_max_for(xLeft, xRight, m_idxStaff).first
                      + uDistance;
        yPos = max(yPos, yMax);
        yPos += m_fontBase;
    }


    //create container shape
    ShapeId idx = 0;
    m_pLyricsShape = LOMSE_NEW GmoShapeLyrics(pLyric, idx++, Color(0,0,0) /*unused*/,
                                              m_libraryScope);

    //create shapes for syllables and elision symbols and compute its total width
    ImoStyle* pStyle = nullptr;
    Color color;
    GmoShape* pSyllableShape;
    LUnits syllablesWidth = 0;
    int numSyllables = pLyric->get_num_text_items();
    for (int i=0; i < numSyllables; ++i)
    {
        //get text for syllable
        ImoLyricsTextInfo* pText = pLyric->get_text_item(i);
        const string& text = pText->get_syllable_text();
        const string& language = pText->get_syllable_language();
        pStyle = pText->get_syllable_style();
        if (pStyle == nullptr)
            pStyle = m_pMeter->get_style_info("Lyrics");
        color = pStyle->color();

        //create shape for this syllable
        pSyllableShape = LOMSE_NEW GmoShapeText(pLyric, idx++, text, pStyle, language,
                                                TextEngraver::k_class_lyric_syllable,
                                                xCur, yPos, m_libraryScope);
        m_pLyricsShape->add(pSyllableShape);
        xCur = pSyllableShape->get_right();

        //cumulative width
        syllablesWidth += pSyllableShape->get_width();

        //add elision symbol
        if (pText->has_elision())
        {
            const string& elision = pText->get_elision_text();
            GmoShape* pShape = LOMSE_NEW GmoShapeText(pLyric, idx++, elision, pStyle, "en",
                                                      TextEngraver::k_class_lyric_elision,
                                                      xCur, yPos, m_libraryScope);
            m_pLyricsShape->add(pShape);
            xCur = pShape->get_right() + tenths_to_logical(2.0);
            syllablesWidth += pShape->get_width() + tenths_to_logical(2.0);
        }
    }

    //compute shift for centering syllables on note head
    LUnits shift = (pNoteShape->get_width() - syllablesWidth) / 2.0f;
    xCur += shift;

    //shift syllables for centering on note head
    m_pLyricsShape->shift_origin(USize(shift, 0.0f));
    LUnits syllablesRight = m_pLyricsShape->get_right();
    m_syllablesLeft[iNote] = m_pLyricsShape->get_left();     //ConPianist
    m_syllablesRight[iNote] = syllablesRight;

    //add shape for hyphenation, if needed
    if (pLyric->has_hyphenation() && !pLyric->has_melisma())
    {
        GmoShape* pShape = LOMSE_NEW GmoShapeText(pLyric, idx++, "-", pStyle, "en",
                                                  TextEngraver::k_class_lyric_hyphenation,
                                                  xCur, yPos, m_libraryScope);
        m_pLyricsShape->add(pShape);
        m_hyphens[iNote] = pShape;      //ConPianist: final place in place_hyphens()

        //shift shape to center between this and next syllable
        if (pNextNoteShape)
        {
            LUnits space = pNextNoteShape->get_left() - syllablesRight;
            LUnits shift = (space - pShape->get_width()) / 2.0f;
            pShape->shift_origin(USize(shift, 0.0f));
        }

        xCur = pShape->get_right();
    }

    //add shape for melisma line, if needed
    if (pLyric->has_melisma())
    {
        LUnits xStart = xCur + tenths_to_logical(3.0f);;
        LUnits xEnd;
        //ConPianist: the line goes to the last note of the melisma (the note where the slur
        //starting at this note ends), not up to the next syllable: the notes between them
        //may not be sung (Pop07, m17: the syllable "on" on two half notes, the next one in
        //the next measure)
        GmoShape* pEndShape = melisma_end_shape(pNoteShape);
        if (pEndShape && pEndShape->get_right() > xStart)
            xEnd = pEndShape->get_right();
        else if (pNextNoteShape)
        {
            xEnd = pNextNoteShape->get_left();
            if (xEnd < xStart)
            {
                //note is in next system. Melisma line to end of current system
                xEnd = m_pInstrEngrv->get_staves_right();
            }
            else
            {
                xEnd -= tenths_to_logical(20.0f);
                if (xEnd < xStart)
                    xEnd = pNextNoteShape->get_left();
            }
        }
        else
            //TODO: Melisma line must extend until last note in this voice
            xEnd = xStart + tenths_to_logical(60.0f);     //TODO

        LUnits width = tenths_to_logical(1.0f);     //TODO engraving option
        LUnits boundsExtraWidth = tenths_to_logical(0.5f);
        GmoShape* pShape = LOMSE_NEW GmoShapeLine(pLyric, idx++, GmoObj::k_shape_line,
                                        xStart, yPos, xEnd, yPos,
                                        width, boundsExtraWidth, k_line_solid, color,
                                        k_edge_normal, k_cap_none, k_cap_none);
        m_pLyricsShape->add(pShape);
    }

    m_pShape = m_pLyricsShape;
    ShapeBoxInfo* pInfo = m_shapesInfo[iNote];
    pInfo->pShape = m_pLyricsShape;
}

//---------------------------------------------------------------------------------------
void LyricEngraver::place_hyphens()
{
    //ConPianist: a hyphen goes in the middle of the gap between its syllable and the next
    //one, not between the syllable and the next note: the next syllable is centered on
    //its note and, when it is wider than the note, starts before it, and the hyphen ran
    //into it. If a barline is in the gap, the hyphen goes in the wider part of the gap,
    //beside the barline, not on it.
    //The spacing algorithm leaves room for a space, the hyphen and a space after the
    //syllable (see TimeSliceNoterest::measure_hyphen())

    size_t numLyrics = m_hyphens.size();
    for (size_t i=0; i + 1 < numLyrics; ++i)
    {
        GmoShape* pHyphen = m_hyphens[i];
        if (pHyphen == nullptr)
            continue;

        LUnits xStart = m_syllablesRight[i];
        LUnits xEnd = m_syllablesLeft[i + 1];
        if (xEnd <= xStart)
            continue;

        for (const auto& barline : m_barlines)
        {
            if (barline.second > xStart && barline.first < xEnd)
            {
                if (barline.first - xStart >= xEnd - barline.second)
                    xEnd = barline.first;
                else
                    xStart = barline.second;
                break;
            }
        }

        LUnits shift = (xStart + xEnd - pHyphen->get_width()) / 2.0f - pHyphen->get_left();
        pHyphen->shift_origin(USize(shift, 0.0f));
        GmoCompositeShape* pLyricsShape =
                static_cast<GmoCompositeShape*>(m_shapesInfo[i]->pShape);
        if (pLyricsShape)
            pLyricsShape->force_recompute_bounds();
    }
}

//---------------------------------------------------------------------------------------
//ConPianist: the shape of the last note of the melisma of a lyric: the note where the slur
//starting at the note of the lyric ends, and then the notes tied to it (the syllable is
//held through them), as far as they are engraved in this system
static ImoStaffObj* conpianist_related_end(ImoStaffObj* pSO, bool fSlur)
{
    if (!pSO || !pSO->has_relations())
        return nullptr;
    for (int i=0; i < pSO->get_num_relations(); ++i)
    {
        ImoRelObj* pRO = pSO->get_relation(i);
        if (pRO && (fSlur ? pRO->is_slur() : pRO->is_tie()) && pRO->get_start_object() == pSO)
            return pRO->get_end_object();
    }
    return nullptr;
}

GmoShape* LyricEngraver::melisma_end_shape(GmoShapeNote* pNoteShape)
{
    if (!m_pShapeOfStaffObj || !pNoteShape)
        return nullptr;
    ImoStaffObj* pSO = dynamic_cast<ImoStaffObj*>(pNoteShape->get_creator_imo());
    ImoStaffObj* pEnd = conpianist_related_end(pSO, true);
    GmoShape* pShape = nullptr;
    for (int n=0; pEnd && n < 32; ++n)
    {
        auto it = m_pShapeOfStaffObj->find(pEnd);
        if (it == m_pShapeOfStaffObj->end())
            break;
        pShape = it->second;
        pEnd = conpianist_related_end(pEnd, false);
    }
    return pShape;
}

//---------------------------------------------------------------------------------------
void LyricEngraver::decide_placement()
{
}

//---------------------------------------------------------------------------------------
void LyricEngraver::measure_text_height(ImoLyric* pLyric)
{
    TextMeter meter(m_libraryScope);

    ImoLyricsTextInfo* pText = pLyric->get_text_item(0);
    ImoStyle* pStyle = pText->get_syllable_style();
    if (pStyle == nullptr)
        pStyle = m_pMeter->get_style_info("Lyrics");

    meter.select_font(pText->get_syllable_language(),
                      pStyle->font_file(),
                      pStyle->font_name(),
                      pStyle->font_size(),
                      pStyle->is_bold(),
                      pStyle->is_italic() );

    m_fontAscender = meter.get_ascender();
    m_fontDescender = meter.get_descender();
    m_fontHeight = meter.get_font_height();
    m_fontBase = m_fontHeight + m_fontDescender;
}


}  //namespace lomse
