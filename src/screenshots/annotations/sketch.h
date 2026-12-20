#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

static bool sketchable(enum Tool tool) { return (tool >= Pencil && tool <= Highlight) || tool == Number; }
static bool sketchableShape(Shape s) { return sketchable(s.tool) && !measuring(s); }

// Deterministic xorshift32 PRNG returning a value in [-1, 1].
static double sketchRand(uint32_t *state) {
    uint32_t x = *state ? *state : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return ((double)(x & 0xffffffu) / 8388607.5) - 1.0;
}

static void sketchLinePass(CGMutablePathRef path, CGPoint a, CGPoint b, double rough, uint32_t *rng, double overshoot) {
    double dx = b.x - a.x, dy = b.y - a.y;
    double len = hypot(dx, dy);
    if (len < 0.5)
        return;
    double nx = -dy / len, ny = dx / len;
    double ux = dx / len, uy = dy / len;
    double amp = fmin(rough, len * 0.065);
    double endJit = fmin(rough * 0.45, len * 0.03);
    CGPoint p0 =
        CGPointMake(a.x - ux * overshoot + sketchRand(rng) * endJit, a.y - uy * overshoot + sketchRand(rng) * endJit);
    CGPoint p3 =
        CGPointMake(b.x + ux * overshoot + sketchRand(rng) * endJit, b.y + uy * overshoot + sketchRand(rng) * endJit);
    double bow = sketchRand(rng) * amp * 1.15;
    CGPoint c1 = CGPointMake(a.x + dx * (0.32 + sketchRand(rng) * 0.08) + nx * (bow + sketchRand(rng) * amp * 0.45),
                             a.y + dy * (0.32 + sketchRand(rng) * 0.08) + ny * (bow + sketchRand(rng) * amp * 0.45));
    CGPoint c2 =
        CGPointMake(a.x + dx * (0.68 + sketchRand(rng) * 0.08) + nx * (bow * 0.8 + sketchRand(rng) * amp * 0.45),
                    a.y + dy * (0.68 + sketchRand(rng) * 0.08) + ny * (bow * 0.8 + sketchRand(rng) * amp * 0.45));
    CGPathMoveToPoint(path, NULL, p0.x, p0.y);
    CGPathAddCurveToPoint(path, NULL, c1.x, c1.y, c2.x, c2.y, p3.x, p3.y);
}

static void sketchSegment(CGMutablePathRef path, CGPoint a, CGPoint b, double rough, uint32_t *rng, bool doublePass) {
    double len = hypot(b.x - a.x, b.y - a.y);
    double over = fmin(rough * 0.4, len * 0.03);
    sketchLinePass(path, a, b, rough, rng, over);
    if (doublePass && len >= 6.0)
        sketchLinePass(path, a, b, rough * 0.85, rng, over * 0.5);
}

static void sketchQuadPass(CGMutablePathRef path, CGPoint a, CGPoint q, CGPoint b, double rough, uint32_t *rng) {
    double len = hypot(q.x - a.x, q.y - a.y) + hypot(b.x - q.x, b.y - q.y);
    double amp = fmin(rough, len * 0.05);
    double endJit = amp * 0.45;
    CGPathMoveToPoint(path, NULL, a.x + sketchRand(rng) * endJit, a.y + sketchRand(rng) * endJit);
    CGPathAddQuadCurveToPoint(path, NULL, q.x + sketchRand(rng) * amp, q.y + sketchRand(rng) * amp,
                              b.x + sketchRand(rng) * endJit, b.y + sketchRand(rng) * endJit);
}

static void sketchCubicPass(CGMutablePathRef path, CGPoint a, CGPoint c1, CGPoint c2, CGPoint b, double rough,
                            uint32_t *rng) {
    double len = hypot(c1.x - a.x, c1.y - a.y) + hypot(c2.x - c1.x, c2.y - c1.y) + hypot(b.x - c2.x, b.y - c2.y);
    double amp = fmin(rough, len * 0.05);
    double endJit = amp * 0.4;
    CGPathMoveToPoint(path, NULL, a.x + sketchRand(rng) * endJit, a.y + sketchRand(rng) * endJit);
    CGPathAddCurveToPoint(path, NULL, c1.x + sketchRand(rng) * amp, c1.y + sketchRand(rng) * amp,
                          c2.x + sketchRand(rng) * amp, c2.y + sketchRand(rng) * amp, b.x + sketchRand(rng) * endJit,
                          b.y + sketchRand(rng) * endJit);
}

// Convert any CGPath (shapes, arrows, callouts, freehand strokes) into a deterministic hand-drawn path.
static CGPathRef sketchFromPath(CGPathRef src, double rough, uint32_t *rng, bool doublePass) {
    CGMutablePathRef out = CGPathCreateMutable();
    __block CGPoint start = CGPointZero, cur = CGPointZero;
    __block bool hasCur = false;
    CGPathApplyWithBlock(src, ^(const CGPathElement *e) {
      switch (e->type) {
      case kCGPathElementMoveToPoint:
          start = cur = e->points[0];
          hasCur = true;
          break;
      case kCGPathElementAddLineToPoint:
          if (hasCur)
              sketchSegment(out, cur, e->points[0], rough, rng, doublePass);
          cur = e->points[0];
          hasCur = true;
          break;
      case kCGPathElementAddQuadCurveToPoint:
          if (hasCur) {
              sketchQuadPass(out, cur, e->points[0], e->points[1], rough, rng);
              if (doublePass)
                  sketchQuadPass(out, cur, e->points[0], e->points[1], rough * 0.85, rng);
          }
          cur = e->points[1];
          hasCur = true;
          break;
      case kCGPathElementAddCurveToPoint:
          if (hasCur) {
              sketchCubicPass(out, cur, e->points[0], e->points[1], e->points[2], rough, rng);
              if (doublePass)
                  sketchCubicPass(out, cur, e->points[0], e->points[1], e->points[2], rough * 0.85, rng);
          }
          cur = e->points[2];
          hasCur = true;
          break;
      case kCGPathElementCloseSubpath:
          if (hasCur && hypot(cur.x - start.x, cur.y - start.y) >= 0.5)
              sketchSegment(out, cur, start, rough, rng, doublePass);
          cur = start;
          break;
      }
    });
    return out;
}

// Organic double-pass hand-drawn ellipse with subtle overlap at the closure point.
static CGPathRef sketchEllipsePath(CGRect box, double rough, uint32_t *rng) {
    CGMutablePathRef out = CGPathCreateMutable();
    double rx = box.size.width / 2., ry = box.size.height / 2.;
    if (rx < 0.5 || ry < 0.5)
        return out;
    double cx = CGRectGetMidX(box), cy = CGRectGetMidY(box);
    double rAmp = fmin(rough * 0.85, fmin(rx, ry) * 0.08);
    enum { Steps = 16 };
    for (int pass = 0; pass < 2; pass++) {
        double phase = sketchRand(rng) * M_PI;
        double sweep = 2. * M_PI + (pass == 0 ? 0.22 : 0.14);
        double scale = pass == 0 ? 1.0 : 0.992;
        CGPoint pts[Steps + 1];
        for (int i = 0; i <= Steps; i++) {
            double t = phase + sweep * ((double)i / Steps);
            double jx = sketchRand(rng) * rAmp;
            double jy = sketchRand(rng) * rAmp;
            pts[i] = CGPointMake(cx + cos(t) * rx * scale + jx, cy + sin(t) * ry * scale + jy);
        }
        CGPathMoveToPoint(out, NULL, pts[0].x, pts[0].y);
        for (int i = 0; i < Steps; i++) {
            CGPoint p0 = pts[i > 0 ? i - 1 : 0];
            CGPoint p1 = pts[i];
            CGPoint p2 = pts[i + 1];
            CGPoint p3 = pts[i + 2 <= Steps ? i + 2 : Steps];
            CGPoint c1 = CGPointMake(p1.x + (p2.x - p0.x) / 6., p1.y + (p2.y - p0.y) / 6.);
            CGPoint c2 = CGPointMake(p2.x - (p3.x - p1.x) / 6., p2.y - (p3.y - p1.y) / 6.);
            CGPathAddCurveToPoint(out, NULL, c1.x, c1.y, c2.x, c2.y, p2.x, p2.y);
        }
    }
    return out;
}

// Smooth freehand wobble: jitters sampled stroke points deterministically without exploding point count.
static CGPathRef sketchFreehandPath(CGPathRef src, CGRect box, double rough, uint32_t *rng) {
    CGMutablePathRef out = CGPathCreateMutable();
    CGRect sb = CGPathGetPathBoundingBox(src);
    double sx = sb.size.width ? box.size.width / sb.size.width : 1.;
    double sy = sb.size.height ? box.size.height / sb.size.height : 1.;
    double amp = fmin(rough * 0.65, 2.2);
    for (int pass = 0; pass < 2; pass++) {
        __block bool first = true;
        __block CGPoint last = CGPointZero;
        double scale = pass == 0 ? 1.0 : 0.85;
        CGPathApplyWithBlock(src, ^(const CGPathElement *e) {
          if (e->type == kCGPathElementMoveToPoint) {
              CGPoint p = CGPointMake((e->points[0].x - sb.origin.x) * sx + sketchRand(rng) * amp * scale,
                                      (e->points[0].y - sb.origin.y) * sy + sketchRand(rng) * amp * scale);
              CGPathMoveToPoint(out, NULL, p.x, p.y);
              last = p;
              first = false;
          } else if (e->type == kCGPathElementAddQuadCurveToPoint) {
              CGPoint c = CGPointMake((e->points[0].x - sb.origin.x) * sx + sketchRand(rng) * amp * scale,
                                      (e->points[0].y - sb.origin.y) * sy + sketchRand(rng) * amp * scale);
              CGPoint p = CGPointMake((e->points[1].x - sb.origin.x) * sx + sketchRand(rng) * amp * scale,
                                      (e->points[1].y - sb.origin.y) * sy + sketchRand(rng) * amp * scale);
              if (first)
                  CGPathMoveToPoint(out, NULL, p.x, p.y);
              else
                  CGPathAddQuadCurveToPoint(out, NULL, c.x, c.y, p.x, p.y);
              last = p;
              first = false;
          } else if (e->type == kCGPathElementAddLineToPoint) {
              CGPoint p = CGPointMake((e->points[0].x - sb.origin.x) * sx + sketchRand(rng) * amp * scale,
                                      (e->points[0].y - sb.origin.y) * sy + sketchRand(rng) * amp * scale);
              if (first)
                  CGPathMoveToPoint(out, NULL, p.x, p.y);
              else if (hypot(p.x - last.x, p.y - last.y) >= 1.0)
                  CGPathAddLineToPoint(out, NULL, p.x, p.y);
              last = p;
              first = false;
          }
        });
        if (!first)
            CGPathAddLineToPoint(out, NULL, last.x, last.y);
    }
    return out;
}

// Deterministic 45-degree hand-drawn hatch lines covering box (clipped by caller).
static CGPathRef sketchHatchPath(CGRect box, double spacing, double rough, uint32_t *rng) {
    CGMutablePathRef out = CGPathCreateMutable();
    double h = box.size.height, w = box.size.width;
    if (h < 1. || w < 1.)
        return out;
    for (double d = -h; d <= w; d += spacing) {
        CGPoint a = CGPointMake(box.origin.x + d, box.origin.y);
        CGPoint b = CGPointMake(box.origin.x + d + h, box.origin.y + h);
        sketchLinePass(out, a, b, rough, rng, 0.);
    }
    return out;
}
