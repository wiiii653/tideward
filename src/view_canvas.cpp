#include "view_draw.hpp"

// SDL's own lines do not survive the half-resolution stage: they are clipped against the unscaled
// viewport, which drops every diagonal outside the top-left quarter, and are drawn half a pixel
// thick, which breaks them up on a GPU. Walking the art grid here gives the same whole pixels on
// every renderer, so a telegraph looks the same in a test capture and in play.
namespace tideward::drawing {

namespace {

int cell(float v, float grid) { return static_cast<int>(std::floor(std::clamp(v/grid,-4096.f,4096.f))); }
int edge(float v, float grid) { return cell(v+grid*.5f,grid); }

// Collects runs of whole art pixels and submits them together.
class Runs {
public:
    Runs(const Canvas& canvas, Color c, Vec at) : cv(canvas), grid(canvas.grid()) {
        c=cv.paint(c,at);
        SDL_SetRenderDrawColor(cv.r,c.r,c.g,c.b,c.a);
    }
    ~Runs() { flush(); }
    Runs(const Runs&) = delete;
    Runs& operator=(const Runs&) = delete;

    void add(int x, int y, int w, int h=1) {
        if (w<=0 || h<=0) return;
        if (count==list.size()) flush();
        list[count++]={x*grid,y*grid,w*grid,h*grid};
        if (cv.bounds) for (Vec p : {Vec{x*grid,y*grid},Vec{(x+w)*grid,(y+h)*grid}}) cv.bounds->add(p);
    }

private:
    void flush() {
        if (count>0) SDL_RenderFillRectsF(cv.r,list.data(),static_cast<int>(count));
        count=0;
    }

    const Canvas& cv;
    float grid;
    std::array<SDL_FRect,64> list;
    std::size_t count=0;
};

} // namespace

void Canvas::rect(float x, float y, float w, float h, Color c) const {
    if (w<=0 || h<=0) return;
    const float g=grid();
    const Vec middle{x+w*.5f,y+h*.5f};
    x+=shift.x;
    y+=shift.y;
    // Shared edges round the same way, so neighbouring rectangles tile without seams.
    const int left=edge(x,g), top=edge(y,g);
    Runs(*this,c,middle).add(left,top,std::max(1,edge(x+w,g)-left),std::max(1,edge(y+h,g)-top));
}

void Canvas::frame(float x, float y, float w, float h, Color c) const {
    if (w<=0 || h<=0) return;
    const float g=grid();
    const Vec middle{x+w*.5f,y+h*.5f};
    x+=shift.x;
    y+=shift.y;
    const int left=edge(x,g), top=edge(y,g);
    const int across=std::max(1,edge(x+w,g)-left), down=std::max(1,edge(y+h,g)-top);
    Runs runs(*this,c,middle);
    runs.add(left,top,across);
    if (down>1) runs.add(left,top+down-1,across);
    runs.add(left,top+1,1,down-2);
    if (across>1) runs.add(left+across-1,top+1,1,down-2);
}

void Canvas::line(Vec a, Vec b, Color c) const {
    const float g=grid();
    const Vec middle=(a+b)*.5f;
    a+=shift;
    b+=shift;
    int x=cell(a.x,g), y=cell(a.y,g);
    const int endX=cell(b.x,g), endY=cell(b.y,g);
    const int dx=std::abs(endX-x), dy=std::abs(endY-y);
    const int stepX=endX<x ? -1 : 1, stepY=endY<y ? -1 : 1;
    Runs runs(*this,c,middle);
    if (dx>=dy) {
        int error=dx/2, start=x;
        for (int i=0;i<=dx;++i,x+=stepX) {
            error-=dy;
            if (error>=0 && i<dx) continue;
            runs.add(std::min(start,x),y,std::abs(x-start)+1);
            start=x+stepX;
            y+=stepY;
            error+=dx;
        }
    } else {
        int error=dy/2, start=y;
        for (int i=0;i<=dy;++i,y+=stepY) {
            error-=dx;
            if (error>=0 && i<dy) continue;
            runs.add(x,std::min(start,y),1,std::abs(y-start)+1);
            start=y+stepY;
            x+=stepX;
            error+=dy;
        }
    }
}

void Canvas::disk(Vec center, float rx, float ry, Color c, bool filled) const {
    ring(center,rx,ry,filled ? 0 : grid(),c);
}

// Rows never overlap, so translucent rings and disks blend evenly. Zero thickness fills the ellipse.
void Canvas::ring(Vec center, float rx, float ry, float thickness, Color c) const {
    if (rx<=0 || ry<=0) return;
    const float g=grid();
    const Vec middle=center;
    center+=shift;
    const auto reach=[](float y, float across, float down) {
        const float t=y/down;
        return across>0 && down>0 && t*t<1 ? across*std::sqrt(1-t*t) : -1.f;
    };
    if (thickness>0) thickness=std::max(thickness,g);
    const bool hollow=thickness>0 && rx>thickness && ry>thickness;
    const int first=cell(center.y-ry,g), last=cell(center.y+ry,g);
    Runs runs(*this,c,middle);
    bool drawn=false;
    for (int row=first;row<=last;++row) {
        const float y=(row+.5f)*g-center.y;
        const float outer=reach(y,rx,ry);
        if (outer<0) continue;
        const int left=edge(center.x-outer,g), right=edge(center.x+outer,g);
        if (right<=left) continue;
        drawn=true;
        const float inner=hollow ? reach(y,rx-thickness,ry-thickness) : -1.f;
        const int from=edge(center.x-inner,g), to=edge(center.x+inner,g);
        if (inner<0 || to<=from) {
            runs.add(left,row,right-left);
            continue;
        }
        // Steep sides still get a whole pixel.
        runs.add(left,row,std::max(1,from-left));
        runs.add(std::min(to,right-1),row,std::max(1,right-to));
    }
    if (!drawn) runs.add(cell(center.x,g),cell(center.y,g),1);
}

} // namespace tideward::drawing
