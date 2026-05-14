#pragma once
#include <opencv2/opencv.hpp>
#include <string>
#include <mupdf/fitz.h>

class PageRenderer {
public: 
	PageRenderer(const std::string& path);
	~PageRenderer();
	
	// короче рендерит страницу и возвращает опенсиви мат
	cv::Mat render_page(int page_num, float dpi);
	
private: 
	fz_context *ctx;
	fz_document *doc;
};