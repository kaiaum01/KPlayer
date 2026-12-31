static float clampf(float v, float lo, float hi) {
  return v < lo ? lo : v > hi ? hi : v;
}
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }

static float sd_circle(float px, float py, float cx, float cy, float r) {
  float dx = px - cx, dy = py - cy;
  return sqrtf(dx * dx + dy * dy) - r;
}

static float sd_box(float px, float py, float cx, float cy, float hx, float hy, float r) {
  float dx = fabsf(px - cx) - (hx - r);
  float dy = fabsf(py - cy) - (hy - r);
  float ax = maxf(dx, 0.0f), ay = maxf(dy, 0.0f);
  return sqrtf(ax * ax + ay * ay) + minf(maxf(dx, dy), 0.0f) - r;
}

static float sd_seg(float px, float py, float ax, float ay, float bx, float by, float r) {
  float pax = px - ax, pay = py - ay;
  float bax = bx - ax, bay = by - ay;
  float d = bax * bax + bay * bay;
  float h = d > 1e-6f ? clampf((pax * bax + pay * bay) / d, 0.0f, 1.0f) : 0.0f;
  float dx = pax - bax * h, dy = pay - bay * h;
  return sqrtf(dx * dx + dy * dy) - r;
}

static float sd_arc(float px, float py, float cx, float cy, float r,
                    float center_ang, float half_ang, float thick) {
  float x = px - cx, y = py - cy;
  float cs = cosf(-center_ang), sn = sinf(-center_ang);
  float rx = x * cs - y * sn;
  float ry = fabsf(x * sn + y * cs);
  float scx = cosf(half_ang), scy = sinf(half_ang);
  if (scy * rx > scx * ry) {
    float dx = rx - scx * r, dy = ry - scy * r;
    return sqrtf(dx * dx + dy * dy) - thick;
  }
  return fabsf(sqrtf(rx * rx + ry * ry) - r) - thick;
}

static float sd_tri(float px, float py,
                    float ax, float ay, float bx, float by, float cx, float cy) {
  float e0x = bx - ax, e0y = by - ay;
  float e1x = cx - bx, e1y = cy - by;
  float e2x = ax - cx, e2y = ay - cy;
  float v0x = px - ax, v0y = py - ay;
  float v1x = px - bx, v1y = py - by;
  float v2x = px - cx, v2y = py - cy;
  float t0 = clampf((v0x * e0x + v0y * e0y) / (e0x * e0x + e0y * e0y), 0.0f, 1.0f);
  float t1 = clampf((v1x * e1x + v1y * e1y) / (e1x * e1x + e1y * e1y), 0.0f, 1.0f);
  float t2 = clampf((v2x * e2x + v2y * e2y) / (e2x * e2x + e2y * e2y), 0.0f, 1.0f);
  float p0x = v0x - e0x * t0, p0y = v0y - e0y * t0;
  float p1x = v1x - e1x * t1, p1y = v1y - e1y * t1;
  float p2x = v2x - e2x * t2, p2y = v2y - e2y * t2;
  float s = e0x * e2y - e0y * e2x;
  float d0 = p0x * p0x + p0y * p0y;
  float d1 = p1x * p1x + p1y * p1y;
  float d2 = p2x * p2x + p2y * p2y;
  float s0 = s * (v0x * e0y - v0y * e0x);
  float s1 = s * (v1x * e1y - v1y * e1x);
  float s2 = s * (v2x * e2y - v2y * e2x);
  float d = minf(d0, minf(d1, d2));
  float min_s = minf(s0, minf(s1, s2));
  return -sqrtf(d) * (min_s >= 0.0f ? 1.0f : -1.0f);
}

static float sd_rtri(float px, float py,
                     float ax, float ay, float bx, float by, float cx, float cy, float r) {
  return sd_tri(px, py, ax, ay, bx, by, cx, cy) - r;
}

static float sd_heart(float px, float py) {
  /* Centered normalized heart around (0,0), ~0.72 wide */
  float x = fabsf(px * 1.45f);
  float y = (0.34f - py) * 1.42f;
  if (y + x > 1.0f) {
    float dx = x - 0.25f, dy = y - 0.75f;
    return (sqrtf(dx * dx + dy * dy) - 0.35355339f) / 1.42f;
  }
  float dx1 = x, dy1 = y - 1.0f;
  float c = 0.5f * maxf(x + y, 0.0f);
  float dx2 = x - c, dy2 = y - c;
  float d = sqrtf(minf(dx1 * dx1 + dy1 * dy1, dx2 * dx2 + dy2 * dy2));
  float sign = (x - y < 0.0f) ? -1.0f : 1.0f;
  return (d * sign) / 1.42f;
}

static float sd_control(int id, float x, float y) {
  /* Normalized cell coordinates: x,y in [-1, 1], drawable safe area ~[-0.76, 0.76]. */
  const float sw = 0.068f;
  switch (id) {
    case 0: /* play */
      return sd_rtri(x, y, -0.34f, -0.50f, 0.52f, 0.0f, -0.34f, 0.50f, 0.075f);
    case 1: /* pause */
      return minf(sd_box(x, y, -0.25f, 0.0f, 0.145f, 0.54f, 0.06f),
                  sd_box(x, y,  0.25f, 0.0f, 0.145f, 0.54f, 0.06f));
    case 2: /* prev */
      return minf(sd_box(x, y, -0.44f, 0.0f, 0.095f, 0.50f, 0.045f),
                  sd_rtri(x, y, 0.44f, -0.44f, -0.22f, 0.0f, 0.44f, 0.44f, 0.06f));
    case 3: /* rewind */
      return minf(sd_rtri(x, y, 0.02f, -0.40f, -0.56f, 0.0f, 0.02f, 0.40f, 0.05f),
                  sd_rtri(x, y, 0.60f, -0.40f,  0.02f, 0.0f, 0.60f, 0.40f, 0.05f));
    case 4: /* forward */
      return minf(sd_rtri(x, y, -0.60f, -0.40f, -0.02f, 0.0f, -0.60f, 0.40f, 0.05f),
                  sd_rtri(x, y, -0.02f, -0.40f,  0.56f, 0.0f, -0.02f, 0.40f, 0.05f));
    case 5: /* next */
      return minf(sd_box(x, y, 0.44f, 0.0f, 0.095f, 0.50f, 0.045f),
                  sd_rtri(x, y, -0.44f, -0.44f, 0.22f, 0.0f, -0.44f, 0.44f, 0.06f));
    case 6: { /* shuffle */
      float d = sd_seg(x, y, -0.62f, 0.34f, -0.24f, 0.34f, sw);
      d = minf(d, sd_seg(x, y, -0.24f, 0.34f, 0.24f, -0.34f, sw));
      d = minf(d, sd_seg(x, y, 0.24f, -0.34f, 0.56f, -0.34f, sw));
      d = minf(d, sd_seg(x, y, -0.62f, -0.34f, -0.24f, -0.34f, sw));
      d = minf(d, sd_seg(x, y, -0.24f, -0.34f, -0.08f, -0.12f, sw));
      d = minf(d, sd_seg(x, y, 0.08f, 0.12f, 0.24f, 0.34f, sw));
      d = minf(d, sd_seg(x, y, 0.24f, 0.34f, 0.56f, 0.34f, sw));
      d = minf(d, sd_rtri(x, y, 0.44f, -0.52f, 0.72f, -0.34f, 0.44f, -0.16f, 0.025f));
      d = minf(d, sd_rtri(x, y, 0.44f,  0.16f, 0.72f,  0.34f, 0.44f,  0.52f, 0.025f));
      return d;
    }
    case 7: { /* repeat */
      float top = sd_box(x, y, 0.0f, 0.0f, 0.56f, 0.36f, 0.19f);
      float ring = fabsf(top) - sw;
      float d = maxf(ring, -sd_box(x, y, 0.36f, -0.36f, 0.18f, 0.14f, 0.0f));
      d = maxf(d, -sd_box(x, y, -0.36f, 0.36f, 0.18f, 0.14f, 0.0f));
      d = minf(d, sd_rtri(x, y, 0.16f, -0.54f, 0.44f, -0.36f, 0.16f, -0.18f, 0.025f));
      d = minf(d, sd_rtri(x, y, -0.16f, 0.18f, -0.44f, 0.36f, -0.16f, 0.54f, 0.025f));
      return d;
    }
    case 8: /* heart outline */
      return fabsf(sd_heart(x, y) + 0.03f) - 0.068f;
    case 9: /* heart filled */
      return sd_heart(x, y) - 0.025f;
    case 10: case 11: case 12: case 13: { /* volume variants */
      float d = sd_box(x, y, -0.44f, 0.0f, 0.18f, 0.22f, 0.04f);
      d = minf(d, sd_rtri(x, y, -0.38f, 0.0f, 0.04f, -0.48f, 0.04f, 0.48f, 0.04f));
      if (id == 13) { /* mute X */
        d = minf(d, sd_seg(x, y, 0.24f, -0.22f, 0.64f, 0.22f, 0.06f));
        d = minf(d, sd_seg(x, y, 0.64f, -0.22f, 0.24f, 0.22f, 0.06f));
      } else {
        int waves = id == 11 ? 1 : id == 10 ? 2 : 3;
        for (int w = 0; w < waves; w++) {
          float rad = 0.24f + w * 0.19f;
          float lim = w == 0 ? 0.72f : w == 1 ? 0.68f : 0.64f;
          d = minf(d, sd_arc(x, y, 0.02f, 0.0f, rad, 0.0f, lim, 0.048f));
        }
      }
      return d;
    }
    case 14: { /* list */
      float d = 1e5f;
      for (int i = -1; i <= 1; i++) {
        float yy = i * 0.34f;
        d = minf(d, sd_circle(x, y, -0.50f, yy, 0.085f));
        d = minf(d, sd_seg(x, y, -0.22f, yy, 0.56f, yy, 0.068f));
      }
      return d;
    }
    case 15: { /* screen / frame */
      float outer = fabsf(sd_box(x, y, 0.0f, -0.06f, 0.62f, 0.42f, 0.10f)) - 0.065f;
      float stand = sd_seg(x, y, -0.28f, 0.52f, 0.28f, 0.52f, 0.06f);
      float neck  = sd_seg(x, y, 0.0f, 0.34f, 0.0f, 0.52f, 0.06f);
      return minf(outer, minf(stand, neck));
    }
    case 16: { /* fullscreen corners */
      float d = 1e5f;
      float s[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
      for (int i = 0; i < 4; i++) {
        float sx = s[i][0], sy = s[i][1];
        d = minf(d, sd_seg(x, y, sx * 0.56f, sy * 0.52f, sx * 0.22f, sy * 0.52f, 0.068f));
        d = minf(d, sd_seg(x, y, sx * 0.56f, sy * 0.52f, sx * 0.56f, sy * 0.18f, 0.068f));
      }
      return d;
    }
  }
  return 1e5f;
}

static float sd_category(int id, float x, float y) {
  switch (id) {
    case 0: { /* Músicas: beamed eighth notes */
      float n1 = sd_circle(x * 0.90f, y, -0.32f, 0.38f, 0.18f);
      float n2 = sd_circle(x * 0.90f, y,  0.30f, 0.27f, 0.18f);
      float s1 = sd_seg(x, y, -0.19f, 0.36f, -0.19f, -0.44f, 0.055f);
      float s2 = sd_seg(x, y,  0.43f, 0.25f,  0.43f, -0.55f, 0.055f);
      float b1 = sd_seg(x, y, -0.19f, -0.44f, 0.43f, -0.55f, 0.075f);
      float b2 = sd_seg(x, y, -0.19f, -0.24f, 0.43f, -0.35f, 0.055f);
      return minf(minf(n1, n2), minf(minf(s1, s2), minf(b1, b2)));
    }
    case 1: { /* Vídeos: rounded cinema frame + play triangle */
      float frame = sd_box(x, y, 0.0f, 0.0f, 0.68f, 0.50f, 0.14f);
      float rim = fabsf(frame) - 0.060f;
      float tri = sd_rtri(x, y, -0.16f, -0.24f, 0.26f, 0.0f, -0.16f, 0.24f, 0.045f);
      return minf(rim, tri);
    }
    case 2: { /* Pastas: sleek folder silhouette */
      float tab = sd_box(x, y, -0.30f, -0.34f, 0.30f, 0.14f, 0.07f);
      float body = sd_box(x, y, 0.0f, 0.08f, 0.66f, 0.44f, 0.10f);
      float outer = minf(tab, body);
      float inner = sd_box(x, y, 0.0f, 0.12f, 0.53f, 0.31f, 0.05f);
      return maxf(outer, -inner);
    }
    case 3: { /* Rádio: receiver body + antenna + speaker dial + bars */
      float body = fabsf(sd_box(x, y, 0.0f, 0.14f, 0.66f, 0.42f, 0.10f)) - 0.055f;
      float ant = sd_seg(x, y, -0.36f, -0.26f, 0.34f, -0.58f, 0.048f);
      float dial = fabsf(sd_circle(x, y, -0.26f, 0.14f, 0.18f)) - 0.05f;
      float bar1 = sd_seg(x, y, 0.12f, 0.02f, 0.46f, 0.02f, 0.045f);
      float bar2 = sd_seg(x, y, 0.12f, 0.24f, 0.46f, 0.24f, 0.045f);
      return minf(minf(body, ant), minf(dial, minf(bar1, bar2)));
    }
    case 4: { /* IPTV: widescreen TV + bunny ears + stand */
      float tv = fabsf(sd_box(x, y, 0.0f, 0.06f, 0.66f, 0.42f, 0.10f)) - 0.058f;
      float ear1 = sd_seg(x, y, -0.02f, -0.36f, -0.32f, -0.64f, 0.048f);
      float ear2 = sd_seg(x, y,  0.02f, -0.36f,  0.32f, -0.64f, 0.048f);
      float base = sd_seg(x, y, -0.28f, 0.58f, 0.28f, 0.58f, 0.052f);
      float live = sd_circle(x, y, 0.0f, 0.06f, 0.13f);
      return minf(minf(tv, base), minf(minf(ear1, ear2), live));
    }
    case 5: { /* Futebol: crisp soccer ball with pentagon center + outer seams */
      float outer = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.62f)) - 0.056f;
      float pent = -1e5f;
      for (int i = 0; i < 5; i++) {
        float ang = -0.5f * (float)M_PI + (float)i * (2.0f * (float)M_PI / 5.0f);
        float proj = x * cosf(ang) + y * sinf(ang) - 0.21f;
        if (proj > pent) pent = proj;
      }
      pent -= 0.02f;
      float seams = 1e5f;
      for (int i = 0; i < 5; i++) {
        float ang = -0.5f * (float)M_PI + (float)i * (2.0f * (float)M_PI / 5.0f) + (float)M_PI / 5.0f;
        float r0 = 0.24f, r1 = 0.51f;
        seams = minf(seams, sd_seg(x, y, cosf(ang)*r0, sinf(ang)*r0,
                                         cosf(ang)*r1, sinf(ang)*r1, 0.036f));
        float aL = ang - 0.34f, aR = ang + 0.34f;
        seams = minf(seams, sd_seg(x, y, cosf(ang)*r1, sinf(ang)*r1,
                                         cosf(aL)*0.60f, sinf(aL)*0.60f, 0.032f));
        seams = minf(seams, sd_seg(x, y, cosf(ang)*r1, sinf(ang)*r1,
                                         cosf(aR)*0.60f, sinf(aR)*0.60f, 0.032f));
      }
      return minf(outer, minf(pent, seams));
    }
    case 6: { /* Casa Smart: modern lightbulb */
      float bulb = fabsf(sd_circle(x, y, 0.0f, -0.14f, 0.44f)) - 0.056f;
      bulb = maxf(bulb, -sd_box(x, y, 0.0f, 0.42f, 0.34f, 0.24f, 0.0f));
      float neck_l = sd_seg(x, y, -0.24f, 0.22f, -0.20f, 0.40f, 0.054f);
      float neck_r = sd_seg(x, y,  0.24f, 0.22f,  0.20f, 0.40f, 0.054f);
      float b1 = sd_seg(x, y, -0.20f, 0.42f, 0.20f, 0.42f, 0.054f);
      float b2 = sd_seg(x, y, -0.16f, 0.59f, 0.16f, 0.59f, 0.054f);
      float glow = sd_seg(x, y, 0.0f, -0.26f, 0.0f, -0.02f, 0.044f);
      return minf(minf(bulb, glow), minf(minf(neck_l, neck_r), minf(b1, b2)));
    }
    case 7: { /* Clima: sun + sleek cloud silhouette */
      float sun = fabsf(sd_circle(x, y, 0.28f, -0.26f, 0.22f)) - 0.05f;
      float r1 = sd_seg(x, y, 0.28f, -0.60f, 0.28f, -0.68f, 0.045f);
      float r2 = sd_seg(x, y, 0.52f, -0.50f, 0.58f, -0.56f, 0.045f);
      float r3 = sd_seg(x, y, 0.62f, -0.26f, 0.70f, -0.26f, 0.045f);
      float c1 = sd_circle(x, y, -0.20f, 0.18f, 0.26f);
      float c2 = sd_circle(x, y,  0.14f, 0.22f, 0.22f);
      float cb = sd_box(x, y, -0.03f, 0.30f, 0.38f, 0.16f, 0.14f);
      float cloud = minf(minf(c1, c2), cb);
      float cloud_rim = fabsf(cloud) - 0.054f;
      float mask_sun = minf(sun, minf(r1, minf(r2, r3)));
      return minf(cloud_rim, maxf(mask_sun, -cloud));
    }
    case 8: { /* Wi-Fi: 3 concentric arcs + dot */
      float d = sd_circle(x, y, 0.0f, 0.44f, 0.095f);
      d = minf(d, sd_arc(x, y, 0.0f, 0.44f, 0.30f, -0.5f * (float)M_PI, 0.78f, 0.055f));
      d = minf(d, sd_arc(x, y, 0.0f, 0.44f, 0.54f, -0.5f * (float)M_PI, 0.76f, 0.055f));
      d = minf(d, sd_arc(x, y, 0.0f, 0.44f, 0.78f, -0.5f * (float)M_PI, 0.74f, 0.055f));
      return d;
    }
    case 9: { /* Opções: 3 crisp horizontal sliders */
      float ys[3] = {-0.40f, 0.0f, 0.40f};
      float kx[3] = {-0.22f, 0.24f, -0.06f};
      float d = 1e5f;
      for (int i = 0; i < 3; i++) {
        float bar = sd_seg(x, y, -0.62f, ys[i], 0.62f, ys[i], 0.052f);
        float knob_in = sd_circle(x, y, kx[i], ys[i], 0.16f);
        bar = maxf(bar, -(knob_in + 0.04f));
        float knob = fabsf(sd_circle(x, y, kx[i], ys[i], 0.135f)) - 0.052f;
        d = minf(d, minf(bar, knob));
      }
      return d;
    }
    case 10: { /* Podcasts: microphone capsule + cradle + broadcast arcs */
      float mic = sd_box(x, y, 0.0f, -0.14f, 0.18f, 0.28f, 0.17f);
      float cradle = sd_arc(x, y, 0.0f, -0.02f, 0.34f, 0.5f * (float)M_PI, 1.48f, 0.052f);
      float stem = sd_seg(x, y, 0.0f, 0.32f, 0.0f, 0.58f, 0.052f);
      float base = sd_seg(x, y, -0.24f, 0.58f, 0.24f, 0.58f, 0.052f);
      float aL = sd_arc(x, y, 0.0f, -0.10f, 0.58f, (float)M_PI, 0.62f, 0.048f);
      float aR = sd_arc(x, y, 0.0f, -0.10f, 0.58f, 0.0f, 0.62f, 0.048f);
      return minf(minf(mic, cradle), minf(minf(stem, base), minf(aL, aR)));
    }
    case 11: { /* YouTube Music: rounded play emblem */
      float outer = fabsf(sd_box(x, y, 0.0f, 0.0f, 0.68f, 0.48f, 0.18f)) - 0.058f;
      float tri = sd_rtri(x, y, -0.14f, -0.22f, 0.26f, 0.0f, -0.14f, 0.22f, 0.042f);
      return minf(outer, tri);
    }
    case 12: { /* Desinstalador / Ports: crisp trash can */
      float lid = sd_seg(x, y, -0.52f, -0.34f, 0.52f, -0.34f, 0.056f);
      float handle = fabsf(sd_box(x, y, 0.0f, -0.46f, 0.18f, 0.10f, 0.04f)) - 0.048f;
      handle = maxf(handle, -sd_box(x, y, 0.0f, -0.26f, 0.30f, 0.12f, 0.0f));
      float body = fabsf(sd_box(x, y, 0.0f, 0.14f, 0.38f, 0.44f, 0.08f)) - 0.054f;
      body = maxf(body, -sd_box(x, y, 0.0f, -0.36f, 0.46f, 0.10f, 0.0f));
      float s1 = sd_seg(x, y, -0.14f, -0.06f, -0.14f, 0.36f, 0.046f);
      float s2 = sd_seg(x, y,  0.14f, -0.06f,  0.14f, 0.36f, 0.046f);
      return minf(minf(lid, handle), minf(body, minf(s1, s2)));
    }
    case 13: { /* Explorar: compass ring + diamond needle */
      float ring_d = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.62f)) - 0.058f;
      float n1 = sd_tri(x, y, 0.32f, -0.32f, -0.08f, -0.08f, 0.08f, 0.08f);
      float n2 = sd_tri(x, y, -0.32f, 0.32f, -0.08f, -0.08f, 0.08f, 0.08f);
      float needle = minf(n1, n2) - 0.015f;
      float hole = sd_circle(x, y, 0.0f, 0.0f, 0.065f);
      return minf(ring_d, maxf(needle, -hole));
    }
    case 14: { /* Bluetooth: crisp geometric rune */
      float sw = 0.060f;
      float d = sd_seg(x, y, -0.02f, -0.62f, -0.02f, 0.62f, sw);
      d = minf(d, sd_seg(x, y, -0.02f, -0.62f, 0.38f, -0.28f, sw));
      d = minf(d, sd_seg(x, y, 0.38f, -0.28f, -0.38f, 0.28f, sw));
      d = minf(d, sd_seg(x, y, -0.02f, 0.62f, 0.38f, 0.28f, sw));
      d = minf(d, sd_seg(x, y, 0.38f, 0.28f, -0.38f, -0.28f, sw));
      return d;
    }
    case 15: { /* Opt Controles: gamepad silhouette + D-pad + buttons */
      float pad = fabsf(sd_box(x, y, 0.0f, 0.0f, 0.68f, 0.42f, 0.32f)) - 0.058f;
      float dh = sd_seg(x, y, -0.44f, 0.0f, -0.18f, 0.0f, 0.050f);
      float dv = sd_seg(x, y, -0.31f, -0.13f, -0.31f, 0.13f, 0.050f);
      float b1 = sd_circle(x, y, 0.30f, -0.13f, 0.065f);
      float b2 = sd_circle(x, y, 0.30f,  0.13f, 0.065f);
      float b3 = sd_circle(x, y, 0.17f,  0.00f, 0.065f);
      float b4 = sd_circle(x, y, 0.43f,  0.00f, 0.065f);
      return minf(minf(pad, minf(dh, dv)), minf(minf(b1, b2), minf(b3, b4)));
    }
    case 16: { /* Opt Áudio: 4 balanced equalizer bars */
      float b0 = sd_box(x, y, -0.45f,  0.14f, 0.08f, 0.32f, 0.07f);
      float b1 = sd_box(x, y, -0.15f, -0.06f, 0.08f, 0.52f, 0.07f);
      float b2 = sd_box(x, y,  0.15f,  0.04f, 0.08f, 0.42f, 0.07f);
      float b3 = sd_box(x, y,  0.45f,  0.20f, 0.08f, 0.26f, 0.07f);
      return minf(minf(b0, b1), minf(b2, b3));
    }
    case 17: { /* Opt Tela: monitor with brightness sun */
      float scr = fabsf(sd_box(x, y, 0.0f, -0.10f, 0.64f, 0.42f, 0.10f)) - 0.056f;
      float neck = sd_seg(x, y, 0.0f, 0.32f, 0.0f, 0.54f, 0.054f);
      float base = sd_seg(x, y, -0.28f, 0.54f, 0.28f, 0.54f, 0.054f);
      float sun = sd_circle(x, y, 0.0f, -0.10f, 0.15f);
      return minf(minf(scr, sun), minf(neck, base));
    }
    case 18: { /* Opt Início: 2x2 tile grid (1 filled active) */
      float t0 = fabsf(sd_box(x, y, -0.32f, -0.32f, 0.22f, 0.22f, 0.08f)) - 0.052f;
      float t1 = fabsf(sd_box(x, y,  0.32f, -0.32f, 0.22f, 0.22f, 0.08f)) - 0.052f;
      float t2 = fabsf(sd_box(x, y, -0.32f,  0.32f, 0.22f, 0.22f, 0.08f)) - 0.052f;
      float t3 = sd_box(x, y, 0.32f, 0.32f, 0.24f, 0.24f, 0.08f);
      return minf(minf(t0, t1), minf(t2, t3));
    }
    case 19: { /* Opt Sistema: CPU chip with pins */
      float body = fabsf(sd_box(x, y, 0.0f, 0.0f, 0.42f, 0.42f, 0.09f)) - 0.056f;
      float core = sd_box(x, y, 0.0f, 0.0f, 0.19f, 0.19f, 0.05f);
      float pins = 1e5f;
      float offs[3] = {-0.24f, 0.0f, 0.24f};
      for (int i = 0; i < 3; i++) {
        pins = minf(pins, sd_seg(x, y, offs[i], -0.44f, offs[i], -0.64f, 0.048f));
        pins = minf(pins, sd_seg(x, y, offs[i],  0.44f, offs[i],  0.64f, 0.048f));
        pins = minf(pins, sd_seg(x, y, -0.44f, offs[i], -0.64f, offs[i], 0.048f));
        pins = minf(pins, sd_seg(x, y,  0.44f, offs[i],  0.64f, offs[i], 0.048f));
      }
      return minf(minf(body, core), pins);
    }
    case 20: { /* Opt Atualização: download arrow + tray */
      float stem = sd_seg(x, y, 0.0f, -0.58f, 0.0f, 0.18f, 0.062f);
      float aL = sd_seg(x, y, -0.32f, -0.10f, 0.0f, 0.22f, 0.062f);
      float aR = sd_seg(x, y,  0.32f, -0.10f, 0.0f, 0.22f, 0.062f);
      float tray = sd_seg(x, y, -0.54f, 0.54f, 0.54f, 0.54f, 0.062f);
      float tL = sd_seg(x, y, -0.54f, 0.34f, -0.54f, 0.54f, 0.062f);
      float tR = sd_seg(x, y,  0.54f, 0.34f,  0.54f, 0.54f, 0.062f);
      return minf(minf(stem, minf(aL, aR)), minf(tray, minf(tL, tR)));
    }
    case 21: { /* Opt Sair: power symbol */
      float arc = sd_arc(x, y, 0.0f, 0.06f, 0.50f, 0.5f * (float)M_PI, 2.40f, 0.068f);
      float stem = sd_seg(x, y, 0.0f, -0.60f, 0.0f, 0.02f, 0.068f);
      return minf(arc, stem);
    }
    case 22: { /* Header Fone P2: headphones */
      float band = sd_arc(x, y, 0.0f, 0.06f, 0.52f, -0.5f * (float)M_PI, 1.56f, 0.068f);
      float cupL = sd_box(x, y, -0.48f, 0.28f, 0.14f, 0.26f, 0.09f);
      float cupR = sd_box(x, y,  0.48f, 0.28f, 0.14f, 0.26f, 0.09f);
      return minf(band, minf(cupL, cupR));
    }
    case 23: { /* Header Relógio: clean clock face + hands */
      float ring_d = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.62f)) - 0.068f;
      float h1 = sd_seg(x, y, 0.0f, 0.0f, 0.0f, -0.34f, 0.062f);
      float h2 = sd_seg(x, y, 0.0f, 0.0f, 0.28f, 0.12f, 0.062f);
      return minf(ring_d, minf(h1, h2));
    }
    case 24: { /* Header Wi-Fi compact: bolder arcs for tiny 14-18px display */
      float d = sd_circle(x, y, 0.0f, 0.44f, 0.13f);
      d = minf(d, sd_arc(x, y, 0.0f, 0.44f, 0.36f, -0.5f * (float)M_PI, 0.78f, 0.072f));
      d = minf(d, sd_arc(x, y, 0.0f, 0.44f, 0.68f, -0.5f * (float)M_PI, 0.76f, 0.072f));
      return d;
    }
    case 25: { /* Search magnifying glass */
      float lens = fabsf(sd_circle(x, y, -0.14f, -0.14f, 0.42f)) - 0.068f;
      float handle = sd_seg(x, y, 0.18f, 0.18f, 0.56f, 0.56f, 0.072f);
      return minf(lens, handle);
    }
    case 26: { /* Globe / world channels */
      float outer = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.60f)) - 0.056f;
      float eq = sd_seg(x, y, -0.58f, 0.0f, 0.58f, 0.0f, 0.048f);
      float mer_l = fabsf(sd_circle(x * 1.85f, y, 0.0f, 0.0f, 0.58f)) - 0.048f;
      mer_l = maxf(mer_l, sd_circle(x, y, 0.0f, 0.0f, 0.60f));
      float axis = sd_seg(x, y, 0.0f, -0.58f, 0.0f, 0.58f, 0.042f);
      return minf(minf(outer, eq), minf(mer_l, axis));
    }
    case 27: { /* News / Newspaper */
      float frame = fabsf(sd_box(x, y, 0.0f, 0.0f, 0.58f, 0.56f, 0.11f)) - 0.056f;
      float head = sd_box(x, y, 0.0f, -0.24f, 0.34f, 0.10f, 0.035f);
      float l1 = sd_seg(x, y, -0.32f, 0.06f, 0.24f, 0.06f, 0.048f);
      float l2 = sd_seg(x, y, -0.32f, 0.26f, 0.32f, 0.26f, 0.048f);
      return minf(minf(frame, head), minf(l1, l2));
    }
  }
  return 1e5f;
}

static void stamp_text(const stbtt_fontinfo *face, unsigned char *alpha_buf, int cw, int ch, const char *text, float cap_h, int subtract) {
  if (!face || !text || !text[0]) return;
  float scale = stbtt_ScaleForPixelHeight(face, cap_h);
  int asc, desc, gap;
  stbtt_GetFontVMetrics(face, &asc, &desc, &gap);
  float total_w = 0.0f;
  for (const char *p = text; *p; p++) {
    int a, b;
    stbtt_GetCodepointHMetrics(face, (unsigned char)*p, &a, &b);
    total_w += (float)a * scale;
  }
  float pen_x = ((float)cw - total_w) * 0.5f;
  /* Optical vertical centering using 'H' bbox */
  int bx0, by0, bx1, by1;
  stbtt_GetCodepointBitmapBox(face, 'H', scale, scale, &bx0, &by0, &bx1, &by1);
  float baseline = ((float)ch - (float)(by0 + by1)) * 0.5f;

  for (const char *p = text; *p; p++) {
    int bw, bh, ox, oy, a, b;
    unsigned char *bmp = stbtt_GetCodepointBitmap(face, scale, scale, (unsigned char)*p, &bw, &bh, &ox, &oy);
    if (bmp) {
      for (int y = 0; y < bh; y++) {
        for (int x = 0; x < bw; x++) {
          int tx = (int)lroundf(pen_x) + ox + x;
          int ty = (int)lroundf(baseline) + oy + y;
          if (tx >= 0 && tx < cw && ty >= 0 && ty < ch) {
            size_t idx = (size_t)ty * (size_t)cw + (size_t)tx;
            int ga = bmp[y * bw + x];
            if (subtract) {
              int nv = (int)alpha_buf[idx] - ga;
              alpha_buf[idx] = (unsigned char)(nv < 0 ? 0 : nv);
            } else {
              if (ga > alpha_buf[idx]) alpha_buf[idx] = (unsigned char)ga;
            }
          }
        }
      }
      stbtt_FreeBitmap(bmp, NULL);
    }
    stbtt_GetCodepointHMetrics(face, (unsigned char)*p, &a, &b);
    pen_x += (float)a * scale;
  }
}

/* Coverage mask generated from normalized shapes, shared by the SDL
   renderer and the offline sprite exporter. Caller owns the mask. */
static unsigned char *kp_vector_mask(int kind, int id, int cell, int ss,
                                     const stbtt_fontinfo *face) {
  float aa = 1.15f / (float)cell;
  unsigned char *alpha_buf = (unsigned char *)calloc((size_t)cell * (size_t)cell, 1);
  if (!alpha_buf) return NULL;

  for (int py = 0; py < cell; py++) {
    for (int px = 0; px < cell; px++) {
      float cov = 0.0f;
      for (int sy = 0; sy < ss; sy++) {
        float y = (((float)py + ((float)sy + 0.5f) / (float)ss) / (float)cell) * 2.0f - 1.0f;
        for (int sx = 0; sx < ss; sx++) {
          float x = (((float)px + ((float)sx + 0.5f) / (float)ss) / (float)cell) * 2.0f - 1.0f;
          float d = 1e5f;
          if (kind == 0) d = sd_control(id, x, y);
          else if (kind == 1) d = sd_category(id, x, y);
          else {
            /* Buttons (botoes.png) */
            switch (id) {
              case 0: { /* D-Pad cross with center dimple and 4 directional arrow cutouts */
                float vbar = sd_box(x, y, 0.0f, 0.0f, 0.24f, 0.72f, 0.08f);
                float hbar = sd_box(x, y, 0.0f, 0.0f, 0.72f, 0.24f, 0.08f);
                float cross = minf(vbar, hbar);
                float dot = sd_circle(x, y, 0.0f, 0.0f, 0.10f);
                float up = sd_tri(x, y, 0.0f, -0.57f, -0.10f, -0.40f, 0.10f, -0.40f);
                float dn = sd_tri(x, y, 0.0f,  0.57f,  0.10f,  0.40f, -0.10f,  0.40f);
                float lf = sd_tri(x, y, -0.57f, 0.0f, -0.40f,  0.10f, -0.40f, -0.10f);
                float rt = sd_tri(x, y,  0.57f, 0.0f,  0.40f, -0.10f,  0.40f,  0.10f);
                float cut = minf(dot, minf(minf(up, dn), minf(lf, rt)));
                d = maxf(cross, -cut);
                break;
              }
              case 1: case 2: case 3: case 4: /* A, B, X, Y circular keycap */
                d = sd_circle(x, y, 0.0f, 0.0f, 0.72f);
                break;
              case 5: /* FN compact rounded keycap */
                d = sd_box(x, y, 0.0f, 0.0f, 0.78f, 0.56f, 0.22f);
                break;
              case 6: case 7: /* SELECT / START pill keycap (taller for legibility in footer strips) */
                d = sd_box(x, y, 0.0f, 0.0f, 0.90f, 0.45f, 0.34f);
                break;
              case 8: case 9: /* L3 / R3 analog click badge */
                d = minf(fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.76f)) - 0.075f,
                         sd_circle(x, y, 0.0f, 0.0f, 0.59f));
                break;
              case 10: case 11: case 12: case 13: /* L1, L2, R1, R2 bumper keycaps */
                d = sd_box(x, y, 0.0f, 0.0f, 0.84f, 0.56f, 0.20f);
                break;
              case 14: { /* Analog thumbstick */
                float outer = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.74f)) - 0.08f;
                float inner = sd_circle(x, y, 0.0f, 0.0f, 0.42f);
                d = minf(outer, inner);
                break;
              }
            }
          }
          cov += clampf(0.5f - d / aa, 0.0f, 1.0f);
        }
      }
      cov /= (float)(ss * ss);
      alpha_buf[py * cell + px] = (unsigned char)lroundf(clampf(cov, 0.0f, 1.0f) * 255.0f);
    }
  }

  /* Cut out crisp bold vector typography for button keycaps */
  if (kind == 2) {
    static const char *labels[15] = {
        NULL, "A", "B", "X", "Y", "FN", "SELECT", "START",
        "L3", "R3", "L1", "L2", "R1", "R2", NULL
    };
    if (labels[id]) {
      float cap = (id >= 1 && id <= 4) ? (cell * 0.56f)
                : (id == 5)            ? (cell * 0.40f)
                : (id == 6 || id == 7) ? (cell * 0.28f)
                : (id == 8 || id == 9) ? (cell * 0.36f)
                                       : (cell * 0.42f);
      stamp_text(face, alpha_buf, cell, cell, labels[id], cap, 1);
    }
  }

  return alpha_buf;
}
