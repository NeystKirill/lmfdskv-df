#include "parser_core.hpp"
#include <stdexcept>

PageRenderer::PageRenderer(const std::string& path) {
    ctx = fz_new_context(NULL, NULL, FZ_STORE_DEFAULT);
    fz_register_document_handlers(ctx);
    doc = fz_open_document(ctx, path.c_str());
}

PageRenderer::~PageRenderer() {
    fz_drop_document(ctx, doc);
    fz_drop_context(ctx);
}

cv::Mat PageRenderer::render_page(int page_num, float dpi) {
    float zoom = dpi / 72.0f;
    fz_matrix ctm = fz_scale(zoom, zoom);
    
    fz_page *page = fz_load_page(ctx, doc, page_num);
    
    fz_pixmap *pix = fz_new_pixmap_from_page(ctx, page, ctm, fz_device_rgb(ctx), 0);
    
    cv::Mat image(pix->h, pix->w, CV_8UC3, pix->samples);
    cv::Mat bgr_image;
    cv::cvtColor(image, bgr_image, cv::COLOR_RGB2BGR);
    
    fz_drop_pixmap(ctx, pix);
    fz_drop_page(ctx, page);
    
    return bgr_image.clone();
}