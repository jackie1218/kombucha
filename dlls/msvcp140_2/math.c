/*
 * Special math functions
 *
 * Copyright 2024 Alex Henrie
 * Copyright 2026 Kombucha Contributors
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <float.h>
#include <math.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923
#endif

#define EULER_GAMMA 0.577215664901532860606512090082402431

double __stdcall __std_smf_hypot3(double x, double y, double z)
{
    return hypot(hypot(x, y), z);
}

float __stdcall __std_smf_hypot3f(float x, float y, float z)
{
    return hypotf(hypotf(x, y), z);
}

double __stdcall __std_smf_assoc_laguerre(unsigned int n, unsigned int m, double x)
{
    double l0 = 1.0, l1, lk;
    unsigned int k;

    if (isnan(x)) return x;
    if (n == 0) return 1.0;
    l1 = 1.0 + (double)m - x;
    if (n == 1) return l1;

    for (k = 2; k <= n; k++)
    {
        lk = ((2.0 * k - 1.0 + (double)m - x) * l1 - (k - 1.0 + (double)m) * l0) / (double)k;
        l0 = l1;
        l1 = lk;
    }
    return l1;
}

float __stdcall __std_smf_assoc_laguerref(unsigned int n, unsigned int m, float x)
{
    return (float)__std_smf_assoc_laguerre(n, m, (double)x);
}

double __stdcall __std_smf_laguerre(unsigned int n, double x)
{
    return __std_smf_assoc_laguerre(n, 0, x);
}

float __stdcall __std_smf_laguerref(unsigned int n, float x)
{
    return (float)__std_smf_assoc_laguerre(n, 0, (double)x);
}

double __stdcall __std_smf_legendre(unsigned int l, double x)
{
    double p0 = 1.0, p1 = x, pk;
    unsigned int k;

    if (isnan(x)) return x;
    if (l == 0) return 1.0;
    if (l == 1) return x;

    for (k = 2; k <= l; k++)
    {
        pk = ((2.0 * k - 1.0) * x * p1 - (k - 1.0) * p0) / (double)k;
        p0 = p1;
        p1 = pk;
    }
    return p1;
}

float __stdcall __std_smf_legendref(unsigned int l, float x)
{
    return (float)__std_smf_legendre(l, (double)x);
}

double __stdcall __std_smf_assoc_legendre(unsigned int l, unsigned int m, double x)
{
    double pmm, pmmp1, pll, s;
    unsigned int k;

    if (isnan(x)) return x;
    if (m > l) return 0.0;
    if (m == 0) return __std_smf_legendre(l, x);

    s = sqrt(1.0 - x * x);
    pmm = 1.0;
    for (k = 1; k <= m; k++)
        pmm *= (2.0 * k - 1.0) * s;

    if (l == m) return pmm;

    pmmp1 = x * (2.0 * m + 1.0) * pmm;
    if (l == m + 1) return pmmp1;

    for (k = m + 2; k <= l; k++)
    {
        pll = ((2.0 * k - 1.0) * x * pmmp1 - (double)(k + m - 1) * pmm) / (double)(k - m);
        pmm = pmmp1;
        pmmp1 = pll;
    }
    return pmmp1;
}

float __stdcall __std_smf_assoc_legendref(unsigned int l, unsigned int m, float x)
{
    return (float)__std_smf_assoc_legendre(l, m, (double)x);
}

double __stdcall __std_smf_sph_legendre(unsigned int l, unsigned int m, double theta)
{
    double c, s, y0, y1, yk;
    unsigned int k;

    if (isnan(theta)) return theta;
    if (m > l) return 0.0;

    c = cos(theta);
    s = fabs(sin(theta));

    y0 = 1.0 / sqrt(4.0 * M_PI);
    for (k = 1; k <= m; k++)
        y0 *= -sqrt((2.0 * k + 1.0) / (2.0 * k)) * s;

    if (l == m) return y0;

    y1 = sqrt(2.0 * m + 3.0) * c * y0;
    if (l == m + 1) return y1;

    for (k = m + 2; k <= l; k++)
    {
        double kd = (double)k, md = (double)m;
        double denom = kd * kd - md * md;
        double a = sqrt((4.0 * kd * kd - 1.0) / denom);
        double b = sqrt(((2.0 * kd + 1.0) * ((kd - 1.0) * (kd - 1.0) - md * md)) / ((2.0 * kd - 3.0) * denom));
        yk = a * c * y1 - b * y0;
        y0 = y1;
        y1 = yk;
    }
    return y1;
}

float __stdcall __std_smf_sph_legendref(unsigned int l, unsigned int m, float theta)
{
    return (float)__std_smf_sph_legendre(l, m, (double)theta);
}

double __stdcall __std_smf_hermite(unsigned int n, double x)
{
    double h0 = 1.0, h1 = 2.0 * x, hk;
    unsigned int k;

    if (isnan(x)) return x;
    if (n == 0) return 1.0;
    if (n == 1) return h1;

    for (k = 2; k <= n; k++)
    {
        hk = 2.0 * x * h1 - 2.0 * (k - 1.0) * h0;
        h0 = h1;
        h1 = hk;
    }
    return h1;
}

float __stdcall __std_smf_hermitef(unsigned int n, float x)
{
    return (float)__std_smf_hermite(n, (double)x);
}

static double log_abs_gamma(double x, int *sign)
{
    if (x > 0.0)
    {
        *sign = 1;
        return lgamma(x);
    }
    else
    {
        double f = floor(x);
        double s = sin(M_PI * (x - f));
        if (s == 0.0)
        {
            *sign = 0;
            return INFINITY;
        }
        *sign = (((long long)f) & 1) ? -1 : 1;
        if (s < 0.0) { s = -s; *sign = -*sign; }
        return log(M_PI) - log(s) - lgamma(1.0 - x);
    }
}

double __stdcall __std_smf_beta(double x, double y)
{
    int sx, sy, sxy;
    double lx, ly, lxy;

    if (isnan(x) || isnan(y)) return NAN;
    if (x > 0.0 && y > 0.0)
    {
        if (x + y < 170.0)
            return tgamma(x) * tgamma(y) / tgamma(x + y);
        return exp(lgamma(x) + lgamma(y) - lgamma(x + y));
    }

    lx = log_abs_gamma(x, &sx);
    ly = log_abs_gamma(y, &sy);
    lxy = log_abs_gamma(x + y, &sxy);
    if (sxy == 0) return 0.0;
    if (sx == 0 || sy == 0) return NAN;
    return (double)(sx * sy * sxy) * exp(lx + ly - lxy);
}

float __stdcall __std_smf_betaf(float x, float y)
{
    return (float)__std_smf_beta((double)x, (double)y);
}

/* Carlson symmetric elliptic integrals */
static double carlson_rc(double x, double y)
{
    double xt = x, yt = y, a, s, w = 1.0;
    int i;

    if (yt < 0.0)
    {
        double d = xt - yt;
        yt = -yt;
        w = sqrt(xt) / sqrt(d);
        xt = d;
    }

    for (i = 0; i < 64; i++)
    {
        double sqx = sqrt(xt), sqy = sqrt(yt);
        double lambda = 2.0 * sqx * sqy + yt;
        xt = 0.25 * (xt + lambda);
        yt = 0.25 * (yt + lambda);
        a = (xt + 2.0 * yt) / 3.0;
        s = (yt - a) / a;
        if (fabs(s) < 1e-4) break;
    }
    a = (xt + 2.0 * yt) / 3.0;
    s = (yt - a) / a;
    return w * (1.0 + s * s * (0.3 + s * (1.0 / 7.0 + s * (0.375 + s * (9.0 / 22.0 + s * (159.0 / 208.0 + s * (9.0 / 8.0))))))) / sqrt(a);
}

static double carlson_rf(double x, double y, double z)
{
    double xt = x, yt = y, zt = z, a, dx, dy, dz, e2, e3;
    int i;

    for (i = 0; i < 64; i++)
    {
        double sqx = sqrt(xt), sqy = sqrt(yt), sqz = sqrt(zt);
        double lambda = sqx * sqy + sqy * sqz + sqz * sqx;
        xt = 0.25 * (xt + lambda);
        yt = 0.25 * (yt + lambda);
        zt = 0.25 * (zt + lambda);
        a = (xt + yt + zt) / 3.0;
        dx = (a - xt) / a;
        dy = (a - yt) / a;
        dz = (a - zt) / a;
        if (fmax(fmax(fabs(dx), fabs(dy)), fabs(dz)) < 1e-4) break;
    }
    a = (xt + yt + zt) / 3.0;
    dx = (a - xt) / a;
    dy = (a - yt) / a;
    dz = (a - zt) / a;
    e2 = dx * dy - dz * dz;
    e3 = dx * dy * dz;
    return (1.0 - e2 / 10.0 + e3 / 14.0 + e2 * e2 / 24.0 - 3.0 * e2 * e3 / 44.0) / sqrt(a);
}

static double carlson_rd(double x, double y, double z)
{
    double xt = x, yt = y, zt = z, sum = 0.0, fac = 1.0;
    double a, dx, dy, dz, ea, eb, ec, ed, ee;
    int i;

    for (i = 0; i < 64; i++)
    {
        double sqx = sqrt(xt), sqy = sqrt(yt), sqz = sqrt(zt);
        double lambda = sqx * sqy + sqy * sqz + sqz * sqx;
        sum += fac / (sqz * (zt + lambda));
        fac *= 0.25;
        xt = 0.25 * (xt + lambda);
        yt = 0.25 * (yt + lambda);
        zt = 0.25 * (zt + lambda);
        a = (xt + yt + 3.0 * zt) / 5.0;
        dx = (a - xt) / a;
        dy = (a - yt) / a;
        dz = (a - zt) / a;
        if (fmax(fmax(fabs(dx), fabs(dy)), fabs(dz)) < 1e-4) break;
    }
    a = (xt + yt + 3.0 * zt) / 5.0;
    dx = (a - xt) / a;
    dy = (a - yt) / a;
    dz = (a - zt) / a;
    ea = dx * dy;
    eb = dz * dz;
    ec = ea - eb;
    ed = ea - 6.0 * eb;
    ee = ed + ec + ec;
    return 3.0 * sum + fac * (1.0 + ed * (-3.0 / 14.0 + 9.0 * ed / 88.0 - 4.5 * dz * ee / 26.0)
        + dz * (ee / 6.0 + dz * (-9.0 * ec / 22.0 + 3.0 * dz * ea / 26.0))) / (a * sqrt(a));
}

static double carlson_rj(double x, double y, double z, double p)
{
    double xt = x, yt = y, zt = z, pt = p, sum = 0.0, fac = 1.0;
    double a, dx, dy, dz, dp, ea, eb, ec, ed, ee;
    int i;

    if (pt < 0.0)
    {
        /* Cauchy principal value transformation: sort x <= y <= z */
        double s0 = x, s1 = y, s2 = z, t, q, a0, b0, rf, rc;
        if (s0 > s1) { t = s0; s0 = s1; s1 = t; }
        if (s1 > s2) { t = s1; s1 = s2; s2 = t; }
        if (s0 > s1) { t = s0; s0 = s1; s1 = t; }
        q = -pt;
        a0 = 1.0 / (s1 - pt);
        b0 = a0 * (s2 - s1) * (s1 - s0);
        pt = s1 + b0;
        rf = carlson_rf(s0, s1, s2);
        rc = carlson_rc(s0 * s2 / s1, pt * q / s1);
        return a0 * ((pt - s1) * carlson_rj(s0, s1, s2, pt) - 3.0 * rf + 3.0 * sqrt((s0 * s1 * s2) / (s0 * s2 + q * s1)) * rc);
    }

    for (i = 0; i < 64; i++)
    {
        double sqx = sqrt(xt), sqy = sqrt(yt), sqz = sqrt(zt);
        double lambda = sqx * sqy + sqy * sqz + sqz * sqx;
        double alpha = pt * (sqx + sqy + sqz) + sqx * sqy * sqz;
        double beta = pt * (pt + lambda) * (pt + lambda);
        sum += fac * 3.0 * carlson_rc(alpha * alpha, beta);
        fac *= 0.25;
        xt = 0.25 * (xt + lambda);
        yt = 0.25 * (yt + lambda);
        zt = 0.25 * (zt + lambda);
        pt = 0.25 * (pt + lambda);
        a = (xt + yt + zt + 2.0 * pt) / 5.0;
        dx = (a - xt) / a;
        dy = (a - yt) / a;
        dz = (a - zt) / a;
        dp = (a - pt) / a;
        if (fmax(fmax(fabs(dx), fabs(dy)), fmax(fabs(dz), fabs(dp))) < 1e-4) break;
    }
    a = (xt + yt + zt + 2.0 * pt) / 5.0;
    dx = (a - xt) / a;
    dy = (a - yt) / a;
    dz = (a - zt) / a;
    dp = (a - pt) / a;
    ea = dx * (dy + dz) + dy * dz;
    eb = dx * dy * dz;
    ec = dp * dp;
    ed = ea - 3.0 * ec;
    ee = eb + 2.0 * dp * (ea - ec);
    return sum + fac * (1.0 + ed * (-3.0 / 14.0 + 9.0 * ed / 88.0 - 4.5 * ee / 26.0)
        + eb * (1.0 / 6.0 + dp * (-9.0 / 22.0 + 3.0 * dp / 26.0))
        + dp * ea * (3.0 / 11.0 - dp / 13.0) - dp * ec / 3.0) / (a * sqrt(a));
}

double __stdcall __std_smf_comp_ellint_1(double k)
{
    double k2;
    if (isnan(k)) return k;
    k = fabs(k);
    if (k > 1.0) return NAN;
    if (k == 1.0) return INFINITY;
    k2 = k * k;
    return carlson_rf(0.0, 1.0 - k2, 1.0);
}

float __stdcall __std_smf_comp_ellint_1f(float k)
{
    return (float)__std_smf_comp_ellint_1((double)k);
}

double __stdcall __std_smf_comp_ellint_2(double k)
{
    double k2;
    if (isnan(k)) return k;
    k = fabs(k);
    if (k > 1.0) return NAN;
    if (k == 1.0) return 1.0;
    k2 = k * k;
    return carlson_rf(0.0, 1.0 - k2, 1.0) - (k2 / 3.0) * carlson_rd(0.0, 1.0 - k2, 1.0);
}

float __stdcall __std_smf_comp_ellint_2f(float k)
{
    return (float)__std_smf_comp_ellint_2((double)k);
}

double __stdcall __std_smf_comp_ellint_3(double k, double nu)
{
    double k2;
    if (isnan(k) || isnan(nu)) return NAN;
    k = fabs(k);
    if (k > 1.0) return NAN;
    if (k == 1.0 || nu == 1.0) return INFINITY;
    k2 = k * k;
    return carlson_rf(0.0, 1.0 - k2, 1.0) + (nu / 3.0) * carlson_rj(0.0, 1.0 - k2, 1.0, 1.0 - nu);
}

float __stdcall __std_smf_comp_ellint_3f(float k, float nu)
{
    return (float)__std_smf_comp_ellint_3((double)k, (double)nu);
}

double __stdcall __std_smf_ellint_1(double k, double phi)
{
    double m, psi, s, c, k2, res;
    if (isnan(k) || isnan(phi)) return NAN;
    k = fabs(k);
    if (k > 1.0) return NAN;
    if (phi == 0.0) return 0.0;
    if (k == 1.0 && fabs(phi) < M_PI_2)
        return log((1.0 + sin(phi)) / cos(phi));

    m = round(phi / M_PI);
    psi = phi - m * M_PI;
    s = sin(fabs(psi));
    c = cos(psi);
    k2 = k * k;
    res = s * carlson_rf(c * c, 1.0 - k2 * s * s, 1.0);
    if (psi < 0.0) res = -res;
    if (m != 0.0) res += 2.0 * m * __std_smf_comp_ellint_1(k);
    return res;
}

float __stdcall __std_smf_ellint_1f(float k, float phi)
{
    return (float)__std_smf_ellint_1((double)k, (double)phi);
}

double __stdcall __std_smf_ellint_2(double k, double phi)
{
    double m, psi, s, c, s2, k2, res;
    if (isnan(k) || isnan(phi)) return NAN;
    k = fabs(k);
    if (k > 1.0) return NAN;
    if (phi == 0.0) return 0.0;

    m = round(phi / M_PI);
    psi = phi - m * M_PI;
    s = sin(fabs(psi));
    c = cos(psi);
    s2 = s * s;
    k2 = k * k;
    res = s * carlson_rf(c * c, 1.0 - k2 * s2, 1.0)
        - (k2 * s * s2 / 3.0) * carlson_rd(c * c, 1.0 - k2 * s2, 1.0);
    if (psi < 0.0) res = -res;
    if (m != 0.0) res += 2.0 * m * __std_smf_comp_ellint_2(k);
    return res;
}

float __stdcall __std_smf_ellint_2f(float k, float phi)
{
    return (float)__std_smf_ellint_2((double)k, (double)phi);
}

double __stdcall __std_smf_ellint_3(double k, double nu, double phi)
{
    double m, psi, s, c, s2, k2, res;
    if (isnan(k) || isnan(nu) || isnan(phi)) return NAN;
    k = fabs(k);
    if (k > 1.0) return NAN;
    if (phi == 0.0) return 0.0;

    m = round(phi / M_PI);
    psi = phi - m * M_PI;
    s = sin(fabs(psi));
    c = cos(psi);
    s2 = s * s;
    k2 = k * k;
    if (1.0 - nu * s2 == 0.0) return INFINITY;
    res = s * carlson_rf(c * c, 1.0 - k2 * s2, 1.0)
        + (nu * s * s2 / 3.0) * carlson_rj(c * c, 1.0 - k2 * s2, 1.0, 1.0 - nu * s2);
    if (psi < 0.0) res = -res;
    if (m != 0.0) res += 2.0 * m * __std_smf_comp_ellint_3(k, nu);
    return res;
}

float __stdcall __std_smf_ellint_3f(float k, float nu, float phi)
{
    return (float)__std_smf_ellint_3((double)k, (double)nu, (double)phi);
}

double __stdcall __std_smf_expint(double x)
{
    if (isnan(x)) return x;
    if (x == 0.0) return -INFINITY;
    if (isinf(x)) return x > 0.0 ? INFINITY : 0.0;

    if (x < -1.0)
    {
        /* Continued fraction for -E1(-x) via modified Lentz algorithm */
        double ax = -x;
        double b = ax + 1.0;
        double c = 1.0 / 1e-30;
        double d = 1.0 / b;
        double h = d;
        int i;
        for (i = 1; i <= 200; i++)
        {
            double a = -(double)(i * i);
            double del;
            b += 2.0;
            d = a * d + b;
            if (fabs(d) < 1e-30) d = 1e-30;
            c = b + a / c;
            if (fabs(c) < 1e-30) c = 1e-30;
            d = 1.0 / d;
            del = d * c;
            h *= del;
            if (fabs(del - 1.0) < 1e-15) break;
        }
        return -exp(x) * h;
    }
    else if (x > 40.0)
    {
        /* Asymptotic expansion */
        double sum = 1.0, term = 1.0;
        int k;
        for (k = 1; k <= 60; k++)
        {
            double next = term * (double)k / x;
            if (next > term) break;
            term = next;
            sum += term;
            if (term < 1e-16 * sum) break;
        }
        return exp(x) * sum / x;
    }
    else
    {
        /* Power series */
        double sum = 0.0, term = 1.0;
        int k;
        for (k = 1; k <= 200; k++)
        {
            double add;
            term *= x / (double)k;
            add = term / (double)k;
            sum += add;
            if (fabs(add) < 1e-16 * (fabs(sum) + 1.0)) break;
        }
        return EULER_GAMMA + log(fabs(x)) + sum;
    }
}

float __stdcall __std_smf_expintf(float x)
{
    return (float)__std_smf_expint((double)x);
}

static double riemann_zeta_pos(double s)
{
    /* Borwein acceleration for Dirichlet eta(s) = (1 - 2^(1-s)) * zeta(s) */
    const int n = 22;
    double d[23], sum = 0.0, sign = 1.0;
    int k;

    if (s > 55.0)
        return 1.0 + pow(2.0, -s) + pow(3.0, -s);

    d[0] = 1.0;
    for (k = 1; k <= n; k++)
    {
        double term = 1.0;
        int j;
        /* d_k = d_{k-1} + n * (n+k-1)! * 4^k / ((n-k)! * (2k)!) */
        term = (double)n;
        for (j = 1; j <= k; j++)
            term *= (double)(n + j - 1) * (double)(n - j + 1) * 4.0 / ((double)(2 * j - 1) * (double)(2 * j));
        /* Adjust (n+k-1)! / ((n-k)! * (2k)!) -> above had (n+j-1)*(n-j+1), note (n+k-1)!/(n-k)! = prod_{j=1}^k (n+j-1)*(n-j+1) / n */
        term /= (double)n;
        d[k] = d[k - 1] + (double)n * term;
    }

    for (k = 0; k < n; k++)
    {
        sum += sign * (d[k] - d[n]) / pow((double)(k + 1), s);
        sign = -sign;
    }
    return (-sum / d[n]) / (1.0 - pow(2.0, 1.0 - s));
}

double __stdcall __std_smf_riemann_zeta(double s)
{
    if (isnan(s)) return s;
    if (s == 1.0) return INFINITY;
    if (s == 0.0) return -0.5;
    if (isinf(s)) return s > 0.0 ? 1.0 : NAN;

    if (s < 0.0)
    {
        double f = floor(s);
        if (s == f && (((long long)f) & 1) == 0)
            return 0.0;
        return pow(2.0, s) * pow(M_PI, s - 1.0) * sin(M_PI_2 * s) * tgamma(1.0 - s) * riemann_zeta_pos(1.0 - s);
    }
    return riemann_zeta_pos(s);
}

float __stdcall __std_smf_riemann_zetaf(float s)
{
    return (float)__std_smf_riemann_zeta((double)s);
}

/* Bessel helpers */
static double bessel_j_series(double nu, double x)
{
    double half_x = 0.5 * x;
    double x2 = -half_x * half_x;
    double term = 1.0;
    double sum = 1.0;
    int k;

    for (k = 1; k <= 200; k++)
    {
        term *= x2 / ((double)k * (nu + (double)k));
        sum += term;
        if (fabs(term) < 1e-16 * fabs(sum)) break;
    }
    return exp(nu * log(half_x) - lgamma(nu + 1.0)) * sum;
}

static double bessel_i_series(double nu, double x)
{
    double half_x = 0.5 * x;
    double x2 = half_x * half_x;
    double term = 1.0;
    double sum = 1.0;
    int k;

    for (k = 1; k <= 200; k++)
    {
        term *= x2 / ((double)k * (nu + (double)k));
        sum += term;
        if (fabs(term) < 1e-16 * fabs(sum)) break;
    }
    return exp(nu * log(half_x) - lgamma(nu + 1.0)) * sum;
}

static void bessel_jy_asymp(double nu, double x, double *jval, double *yval)
{
    double mu = 4.0 * nu * nu;
    double p = 1.0, q = (mu - 1.0) / (8.0 * x);
    double term_p = 1.0, term_q = q;
    double chi = x - (0.5 * nu + 0.25) * M_PI;
    double pref = sqrt(2.0 / (M_PI * x));
    double c = cos(chi), s = sin(chi);
    int k;

    for (k = 1; k <= 25; k++)
    {
        double m1 = 4.0 * k - 3.0;
        double m2 = 4.0 * k - 1.0;
        double m3 = 4.0 * k + 1.0;
        double np = -term_p * (mu - m1 * m1) * (mu - m2 * m2) / ((double)(2 * k - 1) * (double)(2 * k) * 64.0 * x * x);
        double nq = -term_q * (mu - m2 * m2) * (mu - m3 * m3) / ((double)(2 * k) * (double)(2 * k + 1) * 64.0 * x * x);
        if (fabs(np) > fabs(term_p) || fabs(nq) > fabs(term_q)) break;
        term_p = np;
        term_q = nq;
        p += term_p;
        q += term_q;
        if (fabs(term_p) < 1e-16 && fabs(term_q) < 1e-16) break;
    }
    *jval = pref * (p * c - q * s);
    *yval = pref * (p * s + q * c);
}

/* Compute J_nu(x) and Y_nu(x) for nu >= 0, x > 0 via Steed's method / Temme series */
static void bessel_jy(double nu, double x, double *rj, double *ry)
{
    double xmu, xmu2, xi, xi2;
    int nl, i;

    if (x >= 25.0 && x > 0.5 * nu * nu + 20.0)
    {
        bessel_jy_asymp(nu, x, rj, ry);
        return;
    }

    nl = (x < 2.0) ? (int)(nu + 0.5) : ((int)(nu - x + 1.5) > 0 ? (int)(nu - x + 1.5) : 0);
    xmu = nu - (double)nl;
    xmu2 = xmu * xmu;
    xi = 1.0 / x;
    xi2 = 2.0 * xi;

    /* CF1: ratio J'_nu / J_nu via modified Lentz */
    {
        double h = nu * xi;
        double b = xi2 * nu;
        double d = 0.0, c, del;
        double f;
        int isign = 1;
        if (h < 1e-30) h = 1e-30;
        c = h;
        for (i = 1; i <= 10000; i++)
        {
            b += xi2;
            d = b - d;
            if (fabs(d) < 1e-30) d = 1e-30;
            c = b - 1.0 / c;
            if (fabs(c) < 1e-30) c = 1e-30;
            d = 1.0 / d;
            del = d * c;
            h = del * h;
            if (d < 0.0) isign = -isign;
            if (fabs(del - 1.0) < 1e-15) break;
        }

        /* Downward recurrence to xmu */
        double rjl = (double)isign * 1e-30;
        double rjpl = h * rjl;
        double rjl1 = rjl;
        double fact = nu * xi;
        for (i = nl; i >= 1; i--)
        {
            double rjtemp = fact * rjl + rjpl;
            fact -= xi;
            rjpl = fact * rjtemp - rjl;
            rjl = rjtemp;
        }
        if (rjl == 0.0) rjl = 1e-16;
        f = rjpl / rjl;

        if (x < 2.0)
        {
            /* Temme series for Y_xmu and Y_{xmu+1} */
            double x2 = 0.5 * x;
            double pimu = M_PI * xmu;
            double fact_pi = (fabs(pimu) < 1e-15) ? 1.0 : pimu / sin(pimu);
            double dd = -log(x2);
            double e = xmu * dd;
            double fact2 = (fabs(e) < 1e-15) ? 1.0 : sinh(e) / e;
            double gam1, gam2, gampl, gammi, ff, e2, p, q, sum, sum1, c0 = 1.0;

            gampl = 1.0 / tgamma(1.0 + xmu);
            gammi = 1.0 / tgamma(1.0 - xmu);
            gam1 = 0.5 * (gammi - gampl) / (fabs(xmu) < 1e-8 ? 1.0 : xmu);
            if (fabs(xmu) < 1e-8)
                gam1 = -EULER_GAMMA;
            gam2 = 0.5 * (gammi + gampl);

            ff = (2.0 / M_PI) * fact_pi * (gam1 * cosh(e) + gam2 * fact2 * dd);
            e2 = exp(e);
            p = e2 / (gampl * M_PI);
            q = 1.0 / (e2 * M_PI * gammi);
            double pimu2 = 0.5 * pimu;
            double fact3 = (fabs(pimu2) < 1e-15) ? 1.0 : sin(pimu2) / pimu2;
            double r = M_PI * pimu2 * fact3 * fact3;
            double h_s = -x2 * x2;
            sum = ff + r * q;
            sum1 = p;
            for (i = 1; i <= 100; i++)
            {
                ff = (i * ff + p + q) / (i * i - xmu2);
                c0 *= h_s / (double)i;
                p /= (double)i - xmu;
                q /= (double)i + xmu;
                del = c0 * (ff + r * q);
                sum += del;
                double del1 = c0 * p - (double)i * del;
                sum1 += del1;
                if (fabs(del) < (1.0 + fabs(sum)) * 1e-16) break;
            }
            double rymu = -sum;
            double ry1 = -sum1 * xi2;
            double rymup = xmu * xi * rymu - ry1;
            double rjmu = (2.0 / (M_PI * x)) / (rymup - f * rymu);

            fact = rjmu / rjl;
            *rj = rjl1 * fact;
            for (i = 1; i <= nl; i++)
            {
                double rytemp = (xmu + i) * xi2 * ry1 - rymu;
                rymu = ry1;
                ry1 = rytemp;
            }
            *ry = rymu;
        }
        else
        {
            /* Steed's CF2 for x >= 2 */
            double a = 0.25 - xmu2;
            double p = -0.5 * xi;
            double q = 1.0;
            double br = 2.0 * x;
            double bi = 2.0;
            double fact_c = a * xi / (p * p + q * q);
            double cr = br + q * fact_c;
            double ci = bi + p * fact_c;
            double den = br * br + bi * bi;
            double dr = br / den;
            double di = -bi / den;
            double dlr = cr * dr - ci * di;
            double dli = cr * di + ci * dr;
            double temp = p * dlr - q * dli;
            q = p * dli + q * dlr;
            p = temp;
            for (i = 2; i <= 10000; i++)
            {
                a += 2 * (i - 1);
                bi += 2.0;
                dr = a * dr + br;
                di = a * di + bi;
                if (fabs(dr) + fabs(di) < 1e-30) dr = 1e-30;
                fact_c = a / (cr * cr + ci * ci);
                cr = br + cr * fact_c;
                ci = bi - ci * fact_c;
                if (fabs(cr) + fabs(ci) < 1e-30) cr = 1e-30;
                den = dr * dr + di * di;
                dr /= den;
                di /= -den;
                dlr = cr * dr - ci * di;
                dli = cr * di + ci * dr;
                temp = p * dlr - q * dli;
                q = p * dli + q * dlr;
                p = temp;
                if (fabs(dlr - 1.0) + fabs(dli) < 1e-15) break;
            }
            double gam = (p - f) / q;
            double rjmu = sqrt((2.0 / (M_PI * x)) / ((p - f) * gam + q));
            if (rjl < 0.0) rjmu = -rjmu;
            double rymu = rjmu * gam;
            double rymup = rymu * (p + q / gam);
            double ry1 = xmu * xi * rymu - rymup;

            fact = rjmu / rjl;
            *rj = rjl1 * fact;
            for (i = 1; i <= nl; i++)
            {
                double rytemp = (xmu + i) * xi2 * ry1 - rymu;
                rymu = ry1;
                ry1 = rytemp;
            }
            *ry = rymu;
        }
    }
}

double __stdcall __std_smf_cyl_bessel_j(double nu, double x)
{
    double rj, ry;
    if (isnan(nu) || isnan(x)) return NAN;
    if (x == 0.0)
    {
        if (nu == 0.0) return 1.0;
        if (nu > 0.0) return 0.0;
        if (nu == floor(nu)) return 0.0;
        return INFINITY;
    }
    if (nu < 0.0)
    {
        double f = floor(nu);
        if (nu == f)
            return ((((long long)f) & 1) ? -1.0 : 1.0) * __std_smf_cyl_bessel_j(-nu, x);
        bessel_jy(-nu, fabs(x), &rj, &ry);
        return cos(M_PI * (-nu)) * rj - sin(M_PI * (-nu)) * ry;
    }
    if (x < 0.0)
    {
        double f = floor(nu);
        if (nu == f)
            return ((((long long)f) & 1) ? -1.0 : 1.0) * __std_smf_cyl_bessel_j(nu, -x);
        return NAN;
    }
    if (x < 10.0 && x < nu + 4.0)
        return bessel_j_series(nu, x);
    bessel_jy(nu, x, &rj, &ry);
    return rj;
}

float __stdcall __std_smf_cyl_bessel_jf(float nu, float x)
{
    return (float)__std_smf_cyl_bessel_j((double)nu, (double)x);
}

double __stdcall __std_smf_cyl_neumann(double nu, double x)
{
    double rj, ry;
    if (isnan(nu) || isnan(x)) return NAN;
    if (x < 0.0) return NAN;
    if (x == 0.0) return -INFINITY;
    if (nu < 0.0)
    {
        double f = floor(nu);
        if (nu == f)
            return ((((long long)f) & 1) ? -1.0 : 1.0) * __std_smf_cyl_neumann(-nu, x);
        bessel_jy(-nu, x, &rj, &ry);
        return cos(M_PI * (-nu)) * ry + sin(M_PI * (-nu)) * rj;
    }
    bessel_jy(nu, x, &rj, &ry);
    return ry;
}

float __stdcall __std_smf_cyl_neumannf(float nu, float x)
{
    return (float)__std_smf_cyl_neumann((double)nu, (double)x);
}

/* Modified Bessel functions I_nu(x) and K_nu(x) for nu >= 0, x > 0 */
static void bessel_ik(double nu, double x, double *ri, double *rk)
{
    int nl = (int)(nu + 0.5);
    double xmu = nu - (double)nl;
    double xmu2 = xmu * xmu;
    double xi = 1.0 / x;
    double xi2 = 2.0 * xi;
    double h = nu * xi;
    double b = xi2 * nu;
    double d = 0.0, c, del;
    int i;

    if (h < 1e-30) h = 1e-30;
    c = h;
    for (i = 1; i <= 10000; i++)
    {
        b += xi2;
        d = 1.0 / (b + d);
        c = b + 1.0 / c;
        del = c * d;
        h = del * h;
        if (fabs(del - 1.0) < 1e-15) break;
    }

    double ril = 1e-30;
    double ripl = h * ril;
    double ril1 = ril;
    double fact = nu * xi;
    for (i = nl; i >= 1; i--)
    {
        double ritemp = fact * ril + ripl;
        fact -= xi;
        ripl = fact * ritemp + ril;
        ril = ritemp;
    }
    double f = ripl / ril;

    double rkmu, rk1;
    if (x < 2.0)
    {
        double x2 = 0.5 * x;
        double pimu = M_PI * xmu;
        double fact_pi = (fabs(pimu) < 1e-15) ? 1.0 : pimu / sin(pimu);
        double dd = -log(x2);
        double e = xmu * dd;
        double fact2 = (fabs(e) < 1e-15) ? 1.0 : sinh(e) / e;
        double gampl = 1.0 / tgamma(1.0 + xmu);
        double gammi = 1.0 / tgamma(1.0 - xmu);
        double gam1 = (fabs(xmu) < 1e-8) ? -EULER_GAMMA : 0.5 * (gammi - gampl) / xmu;
        double gam2 = 0.5 * (gammi + gampl);
        double ff = fact_pi * (gam1 * cosh(e) + gam2 * fact2 * dd);
        double sum = ff;
        double e2 = exp(e);
        double p = 0.5 * e2 / gampl;
        double q = 0.5 / (e2 * gammi);
        double c0 = 1.0;
        double dd2 = x2 * x2;
        double sum1 = p;
        for (i = 1; i <= 100; i++)
        {
            ff = (i * ff + p + q) / (i * i - xmu2);
            c0 *= dd2 / (double)i;
            p /= (double)i - xmu;
            q /= (double)i + xmu;
            del = c0 * ff;
            sum += del;
            double del1 = c0 * (p - (double)i * ff);
            sum1 += del1;
            if (fabs(del) < fabs(sum) * 1e-16) break;
        }
        rkmu = sum;
        rk1 = sum1 * xi2;
    }
    else
    {
        double bb = 2.0 * (1.0 + x);
        double dd = 1.0 / bb;
        double h_cf = dd;
        double delh = dd;
        double q1 = 0.0, q2 = 1.0;
        double a1 = 0.25 - xmu2;
        double q_tot = a1, c_cf = a1, a = -a1;
        double s = 1.0 + q_tot * delh;
        for (i = 2; i <= 10000; i++)
        {
            a -= 2 * (i - 1);
            c_cf = -a * c_cf / (double)i;
            double qnew = (q1 - bb * q2) / a;
            q1 = q2;
            q2 = qnew;
            q_tot += c_cf * qnew;
            bb += 2.0;
            dd = 1.0 / (bb + a * dd);
            delh = (bb * dd - 1.0) * delh;
            h_cf += delh;
            double dels = q_tot * delh;
            s += dels;
            if (fabs(dels / s) < 1e-15) break;
        }
        h_cf = a1 * h_cf;
        rkmu = sqrt(M_PI / (2.0 * x)) * exp(-x) / s;
        rk1 = rkmu * (xmu + x + 0.5 - h_cf) * xi;
    }

    double rkmup = xmu * xi * rkmu - rk1;
    double rimu = xi / (f * rkmu - rkmup);
    *ri = (rimu * ril1) / ril;
    for (i = 1; i <= nl; i++)
    {
        double rktemp = (xmu + i) * xi2 * rk1 + rkmu;
        rkmu = rk1;
        rk1 = rktemp;
    }
    *rk = rkmu;
}

double __stdcall __std_smf_cyl_bessel_i(double nu, double x)
{
    double ri, rk;
    if (isnan(nu) || isnan(x)) return NAN;
    if (x == 0.0)
    {
        if (nu == 0.0) return 1.0;
        if (nu > 0.0) return 0.0;
        if (nu == floor(nu)) return 0.0;
        return INFINITY;
    }
    if (nu < 0.0)
    {
        double f = floor(nu);
        if (nu == f)
            return __std_smf_cyl_bessel_i(-nu, x);
        bessel_ik(-nu, fabs(x), &ri, &rk);
        return ri + (2.0 / M_PI) * sin(M_PI * (-nu)) * rk;
    }
    if (x < 0.0)
    {
        double f = floor(nu);
        if (nu == f)
            return ((((long long)f) & 1) ? -1.0 : 1.0) * __std_smf_cyl_bessel_i(nu, -x);
        return NAN;
    }
    if (x < 12.0 && x < nu + 4.0)
        return bessel_i_series(nu, x);
    bessel_ik(nu, x, &ri, &rk);
    return ri;
}

float __stdcall __std_smf_cyl_bessel_if(float nu, float x)
{
    return (float)__std_smf_cyl_bessel_i((double)nu, (double)x);
}

double __stdcall __std_smf_cyl_bessel_k(double nu, double x)
{
    double ri, rk;
    if (isnan(nu) || isnan(x)) return NAN;
    if (x < 0.0) return NAN;
    if (x == 0.0) return INFINITY;
    if (isinf(x)) return 0.0;
    if (nu < 0.0) nu = -nu;
    bessel_ik(nu, x, &ri, &rk);
    return rk;
}

float __stdcall __std_smf_cyl_bessel_kf(float nu, float x)
{
    return (float)__std_smf_cyl_bessel_k((double)nu, (double)x);
}

double __stdcall __std_smf_sph_bessel(unsigned int n, double x)
{
    if (isnan(x)) return x;
    if (x < 0.0) return NAN;
    if (x == 0.0) return (n == 0) ? 1.0 : 0.0;
    if (isinf(x)) return 0.0;
    if (n == 0) return sin(x) / x;
    if (n == 1) return (sin(x) / x - cos(x)) / x;
    return sqrt(M_PI_2 / x) * __std_smf_cyl_bessel_j((double)n + 0.5, x);
}

float __stdcall __std_smf_sph_besself(unsigned int n, float x)
{
    return (float)__std_smf_sph_bessel(n, (double)x);
}

double __stdcall __std_smf_sph_neumann(unsigned int n, double x)
{
    if (isnan(x)) return x;
    if (x < 0.0) return NAN;
    if (x == 0.0) return -INFINITY;
    if (isinf(x)) return 0.0;
    if (n == 0) return -cos(x) / x;
    if (n == 1) return (-cos(x) / x - sin(x)) / x;
    return sqrt(M_PI_2 / x) * __std_smf_cyl_neumann((double)n + 0.5, x);
}

float __stdcall __std_smf_sph_neumannf(unsigned int n, float x)
{
    return (float)__std_smf_sph_neumann(n, (double)x);
}
