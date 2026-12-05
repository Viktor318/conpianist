/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2026 Viktor Oszkó <oszko.viktor@gmail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "PdfDocument.h"

#if CONPIANIST_PDFIUM
#include <fpdfview.h>

namespace
{
	// PDFium is initialised once, when the first document is opened, and stays initialised
	// until the program ends (it holds only a few caches).
	void InitPdfium()
	{
		static bool initialised = false;
		if (!initialised)
		{
			FPDF_LIBRARY_CONFIG config {};
			config.version = 2;
			FPDF_InitLibraryWithConfig(&config);
			initialised = true;
		}
	}
}

struct PdfDocument::Impl
{
	MemoryBlock data; // PDFium reads the document from here while it is open
	FPDF_DOCUMENT document = nullptr;

	~Impl()
	{
		if (document != nullptr)
		{
			FPDF_CloseDocument(document);
		}
	}
};

bool PdfDocument::IsAvailable()
{
	return true;
}

bool PdfDocument::Open(const File& file)
{
	Close();
	auto impl = std::make_unique<Impl>();
	if (!file.loadFileAsData(impl->data) || impl->data.getSize() == 0)
	{
		return false;
	}
	InitPdfium();
	impl->document = FPDF_LoadMemDocument64(impl->data.getData(), impl->data.getSize(), nullptr);
	if (impl->document == nullptr)
	{
		return false;
	}
	m_impl = std::move(impl);
	m_file = file;
	return true;
}

int PdfDocument::GetPageCount() const
{
	return m_impl != nullptr ? FPDF_GetPageCount(m_impl->document) : 0;
}

juce::Point<float> PdfDocument::GetPageSize(int page) const
{
	double width = 0;
	double height = 0;
	if (m_impl != nullptr && page >= 0 && page < GetPageCount() &&
		FPDF_GetPageSizeByIndex(m_impl->document, page, &width, &height))
	{
		return {float(width), float(height)};
	}
	return {};
}

juce::Image PdfDocument::RenderPage(int page, int width, int height) const
{
	if (m_impl == nullptr || page < 0 || page >= GetPageCount() || width <= 0 || height <= 0)
	{
		return {};
	}
	FPDF_PAGE pdfPage = FPDF_LoadPage(m_impl->document, page);
	if (pdfPage == nullptr)
	{
		return {};
	}

	// PDFium draws straight into the pixels of a software image: the byte order of a JUCE
	// ARGB pixel in memory is B, G, R, A, which is PDFium's BGRA format. The page is opaque
	// (white background), so the premultiplied alpha of JUCE needs no conversion.
	juce::Image image(juce::Image::ARGB, width, height, false, SoftwareImageType());
	{
		juce::Image::BitmapData pixels(image, juce::Image::BitmapData::writeOnly);
		FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(width, height, FPDFBitmap_BGRA,
			pixels.data, pixels.lineStride);
		if (bitmap != nullptr)
		{
			FPDFBitmap_FillRect(bitmap, 0, 0, width, height, 0xFFFFFFFF);
			FPDF_RenderPageBitmap(bitmap, pdfPage, 0, 0, width, height, 0, FPDF_ANNOT);
			FPDFBitmap_Destroy(bitmap);
		}
		else
		{
			image = juce::Image();
		}
	}
	FPDF_ClosePage(pdfPage);

	// drawn by the graphics of the system from now on (Direct2D on Windows): converted once
	// here, so that it is not converted again at every repaint
	return image.isValid() ? NativeImageType().convert(image) : image;
}

#else // without PDFium: no document can be opened

struct PdfDocument::Impl
{
};

bool PdfDocument::IsAvailable()
{
	return false;
}

bool PdfDocument::Open(const File&)
{
	Close();
	return false;
}

int PdfDocument::GetPageCount() const
{
	return 0;
}

juce::Point<float> PdfDocument::GetPageSize(int) const
{
	return {};
}

juce::Image PdfDocument::RenderPage(int, int, int) const
{
	return {};
}

#endif

PdfDocument::PdfDocument() = default;

PdfDocument::~PdfDocument() = default;

void PdfDocument::Close()
{
	m_impl.reset();
	m_file = File();
}

bool PdfDocument::IsOpen() const
{
	return m_impl != nullptr;
}
