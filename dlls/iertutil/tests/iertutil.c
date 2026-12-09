/*
 * Copyright 2024-2026 Zhiyi Zhang for CodeWeavers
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
#define COBJMACROS
#include <stdarg.h>
#include "initguid.h"
#include "roapi.h"
#include "winbase.h"
#include "winstring.h"
#include "wine/debug.h"
#include "wine/test.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"

static void test_IUriRuntimeClassFactory(void)
{
    static const WCHAR *class_name = L"Windows.Foundation.Uri";
    IAgileObject *agile_object = NULL, *tmp_agile_object = NULL;
    IInspectable *inspectable = NULL, *tmp_inspectable = NULL;
    IUriRuntimeClassFactory *uri_factory = NULL;
    IActivationFactory *factory = NULL;
    IUriRuntimeClass *uri_class = NULL;
    HSTRING str, uri;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory failed, hr %#lx.\n", hr);
    WindowsDeleteString(str);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w(class_name));
        RoUninitialize();
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &IID_IInspectable, (void **)&inspectable);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IAgileObject, (void **)&agile_object);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IUriRuntimeClassFactory, (void **)&uri_factory);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClassFactory_QueryInterface(uri_factory, &IID_IInspectable, (void **)&tmp_inspectable);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(tmp_inspectable == inspectable, "QueryInterface IID_IInspectable returned %p, expected %p.\n",
       tmp_inspectable, inspectable);
    IInspectable_Release(tmp_inspectable);
    IInspectable_Release(inspectable);

    hr = IUriRuntimeClassFactory_QueryInterface(uri_factory, &IID_IAgileObject, (void **)&tmp_agile_object);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(tmp_agile_object == agile_object, "QueryInterface IID_IAgileObject returned %p, expected %p.\n",
       tmp_agile_object, agile_object);
    IAgileObject_Release(tmp_agile_object);
    IAgileObject_Release(agile_object);

    /* Test IUriRuntimeClassFactory_CreateUri() */
    hr = WindowsCreateString(L"https://www.winehq.org", wcslen(L"https://www.winehq.org"), &uri);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, NULL, &uri_class);
    ok(hr == E_POINTER, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, uri, &uri_class);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    IUriRuntimeClass_Release(uri_class);

    WindowsDeleteString(uri);

    IUriRuntimeClassFactory_Release(uri_factory);
    IActivationFactory_Release(factory);
    RoUninitialize();
}

static void test_IUriRuntimeClass(void)
{
    static const struct
    {
        const WCHAR *src;
        const WCHAR *RawUri;
        const WCHAR *AbsoluteUri;
        const WCHAR *DisplayUri;
        const WCHAR *Domain;
        const WCHAR *Extension;
        const WCHAR *Fragment;
        const WCHAR *Host;
        const WCHAR *Password;
        const WCHAR *Path;
        const WCHAR *Query;
        const WCHAR *SchemeName;
        const WCHAR *UserName;
        INT32 Port;
        BOOL invalid;
    }
    tests[] =
    {
        /* Invalid URIs */
        {L"://example.com", .invalid = TRUE},
        {L"//", .invalid = TRUE},
        {L"//a", .invalid = TRUE},
        {L"a", .invalid = TRUE},
        {L"///a", .invalid = TRUE},
        {L"http://www.host.com:port", .invalid = TRUE},
        {L"http://example.com:+80/", .invalid = TRUE},
        {L"http://example.com:-80/", .invalid = TRUE},
        {L"http_s://example.com", .invalid = TRUE},
        {L"/a/b/c/./../../g", .invalid = TRUE},
        {L"mid/content=5/../6", .invalid = TRUE},
        {L"#frag", .invalid = TRUE},
        {L"http://example.com/a%2z", .invalid = TRUE},
        {L"http://example.com/a%z", .invalid = TRUE},
        {L"http://u:p?a@", .invalid = TRUE},
        {L"http://[1]/", .invalid = TRUE},
        {L"http://[fe80::1ff:fe23:4567:890a%eth0]/", .invalid = TRUE},
        {L"http://[fe80::1ff:fe23:4567:890a%25eth0]/", .invalid = TRUE},
        /* Valid URIs */
        /* URI syntax tests */
        {L"http:", L"http:", NULL, L"http:", NULL, NULL, NULL, NULL, NULL, NULL, NULL, L"http", NULL, 80},
        {L"http:/", L"http:/", NULL, L"http:/", NULL, NULL, NULL, NULL, NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://u:p@", L"http://u:p@", L"http://u:p@/", L"http:///", NULL, NULL, NULL, NULL, L"p", L"/", NULL, L"http", L"u", 80},
        {L"http://u:p;a@", L"http://u:p;a@", L"http://u:p;a@/", L"http:///", NULL, NULL, NULL, NULL, L"p;a", L"/", NULL, L"http", L"u", 80},
        {L"http://u;a:p@", L"http://u;a:p@", L"http://u;a:p@/", L"http:///", NULL, NULL, NULL, NULL, L"p", L"/", NULL, L"http", L"u;a", 80},
        {L"http://u:p:a@", L"http://u:p:a@", L"http://u:p:a@/", L"http:///", NULL, NULL, NULL, NULL, L"p:a", L"/", NULL, L"http", L"u", 80},
        {L"http://example.com", L"http://example.com", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://example.com/", L"http://example.com/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://example.com:/", L"http://example.com:/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"dummy://example.com:/", L"dummy://example.com:/", L"dummy://example.com:/", L"dummy://example.com:/", L"example.com:", NULL, NULL, L"example.com:", NULL, L"/", NULL, L"dummy", NULL, -1},
        {L"http://example.com:80/", L"http://example.com:80/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"https://example.com:443/", L"https://example.com:443/", L"https://example.com/", L"https://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"https", NULL, 443},
        {L"http://example.com/data", L"http://example.com/data", L"http://example.com/data", L"http://example.com/data", L"example.com", NULL, NULL, L"example.com", NULL, L"/data", NULL, L"http", NULL, 80},
        {L"http://example.com/data/", L"http://example.com/data/", L"http://example.com/data/", L"http://example.com/data/", L"example.com", NULL, NULL, L"example.com", NULL, L"/data/", NULL, L"http", NULL, 80},
        {L"http://u:p@example.com/", L"http://u:p@example.com/", L"http://u:p@example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", L"p", L"/", NULL, L"http", L"u", 80},
        {L"http://u@example.com/", L"http://u@example.com/", L"http://u@example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", L"u", 80},
        {L"http://user:@example.com", L"http://user:@example.com", L"http://user:@example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", L"user", 80},
        {L"http://:pass@example.com", L"http://:pass@example.com", L"http://:pass@example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", L"pass", L"/", NULL, L"http", NULL, 80},
        {L"http://:@example.com", L"http://:@example.com", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"1http://example.com", L"1http://example.com", L"1http://example.com/", L"1http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"1http", NULL, -1},
        {L"ahttp://example.com", L"ahttp://example.com", L"ahttp://example.com/", L"ahttp://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"ahttp", NULL, -1},
        {L"http://example.com?q=a?b", L"http://example.com?q=a?b", L"http://example.com/?q=a?b", L"http://example.com/?q=a?b", L"example.com", NULL, NULL, L"example.com", NULL, L"/", L"?q=a?b", L"http", NULL, 80},
        {L"http://example.com?q=a b", L"http://example.com?q=a b", L"http://example.com/?q=a b", L"http://example.com/?q=a b", L"example.com", NULL, NULL, L"example.com", NULL, L"/", L"?q=a b", L"http", NULL, 80},
        {L"http://example.com#a b", L"http://example.com#a b", L"http://example.com/#a b", L"http://example.com/#a b", L"example.com", NULL, L"#a b", L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://a/b/c?d#e", L"http://a/b/c?d#e", L"http://a/b/c?d#e", L"http://a/b/c?d#e", NULL, NULL, L"#e", L"a", NULL, L"/b/c", L"?d", L"http", NULL, 80},
        {L"mailto:John.Doe@example.com", L"mailto:John.Doe@example.com", L"mailto:John.Doe@example.com", L"mailto:John.Doe@example.com", NULL, L".com", NULL, NULL, NULL, L"John.Doe@example.com", NULL, L"mailto", NULL, -1},
        {L"news:comp.infosystems.www.servers.unix", L"news:comp.infosystems.www.servers.unix", L"news:comp.infosystems.www.servers.unix", L"news:comp.infosystems.www.servers.unix", NULL, L".unix", NULL, NULL, NULL, L"comp.infosystems.www.servers.unix", NULL, L"news", NULL, -1},
        {L"tel:+1-816-555-1212", L"tel:+1-816-555-1212", L"tel:+1-816-555-1212", L"tel:+1-816-555-1212", NULL, NULL, NULL, NULL, NULL, L"+1-816-555-1212", NULL, L"tel", NULL, -1},
        {L"telnet://192.0.2.16:80/", L"telnet://192.0.2.16:80/", L"telnet://192.0.2.16:80/", L"telnet://192.0.2.16:80/", NULL, NULL, NULL, L"192.0.2.16", NULL, L"/", NULL, L"telnet", NULL, 80},
        {L"urn:oasis:names:specification:docbook:dtd:xml:4.1.2", L"urn:oasis:names:specification:docbook:dtd:xml:4.1.2", L"urn:oasis:names:specification:docbook:dtd:xml:4.1.2", L"urn:oasis:names:specification:docbook:dtd:xml:4.1.2", NULL, L".2", NULL, NULL, NULL, L"oasis:names:specification:docbook:dtd:xml:4.1.2", NULL, L"urn", NULL, -1},
        {L"urn:ietf:rfc:2648", L"urn:ietf:rfc:2648", L"urn:ietf:rfc:2648", L"urn:ietf:rfc:2648", NULL, NULL, NULL, NULL, NULL, L"ietf:rfc:2648", NULL, L"urn", NULL, -1},
        /* IPv4 hosts */
        {L"http://1/", L"http://1/", L"http://0.0.0.1/", L"http://0.0.0.1/", NULL, NULL, NULL, L"0.0.0.1", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://1.2/", L"http://1.2/", L"http://1.0.0.2/", L"http://1.0.0.2/", NULL, NULL, NULL, L"1.0.0.2", NULL, L"/", NULL, L"http", NULL, 80},
        {L"dummy://1.2/", L"dummy://1.2/", L"dummy://1.2/", L"dummy://1.2/", NULL, NULL, NULL, L"1.2", NULL, L"/", NULL, L"dummy", NULL, -1},
        {L"http://1.2.3/", L"http://1.2.3/", L"http://1.2.0.3/", L"http://1.2.0.3/", NULL, NULL, NULL, L"1.2.0.3", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://1.2.3.4/", L"http://1.2.3.4/", L"http://1.2.3.4/", L"http://1.2.3.4/", NULL, NULL, NULL, L"1.2.3.4", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://4294967296/", L"http://4294967296/", L"http://4294967296/", L"http://4294967296/", NULL, NULL, NULL, L"4294967296", NULL, L"/", NULL, L"http", NULL, 80},
        /* IPv6 hosts */
        {L"http://[::1]/", L"http://[::1]/", L"http://[::1]/", L"http://[::1]/", NULL, NULL, NULL, L"::1", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://[::1]:8080/", L"http://[::1]:8080/", L"http://[::1]:8080/", L"http://[::1]:8080/", NULL, NULL, NULL, L"::1", NULL, L"/", NULL, L"http", NULL, 8080},
        {L"http://[::ffff:127.0.0.1]/", L"http://[::ffff:127.0.0.1]/", L"http://[::ffff:127.0.0.1]/", L"http://[::ffff:127.0.0.1]/", NULL, NULL, NULL, L"::ffff:127.0.0.1", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://[2001:db8::7]/", L"http://[2001:db8::7]/", L"http://[2001:db8::7]/", L"http://[2001:db8::7]/", NULL, NULL, NULL, L"2001:db8::7", NULL, L"/", NULL, L"http", NULL, 80},
        /* Domain. Domain is the registrable domain name, which is the effective top-level domain plus one */
        {L"http://www.example.com", L"http://www.example.com", L"http://www.example.com/", L"http://www.example.com/", L"example.com", NULL, NULL, L"www.example.com", NULL, L"/", NULL, L"http", NULL, 80},
        /* Default ports */
        {L"ftp://", L"ftp://", L"ftp:///", L"ftp:///", NULL, NULL, NULL, NULL, NULL, L"/", NULL, L"ftp", NULL, 21},
        {L"telnet://", L"telnet://", L"telnet:///", L"telnet:///", NULL, NULL, NULL, NULL, NULL, L"/", NULL, L"telnet", NULL, 23},
        {L"http://", L"http://", L"http:///", L"http:///", NULL, NULL, NULL, NULL, NULL, L"/", NULL, L"http", NULL, 80},
        {L"https://", L"https://", L"https:///", L"https:///", NULL, NULL, NULL, NULL, NULL, L"/", NULL, L"https", NULL, 443},
        {L"https://example.com:0", L"https://example.com:0", L"https://example.com:0/", L"https://example.com:0/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"https", NULL, 0},
        {L"dummy://example.com:0", L"dummy://example.com:0", L"dummy://example.com:0/", L"dummy://example.com:0/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"dummy", NULL, 0},
        /* Extension */
        {L"http://example.com/.txt", L"http://example.com/.txt", L"http://example.com/.txt", L"http://example.com/.txt", L"example.com", L".txt", NULL, L"example.com", NULL, L"/.txt", NULL, L"http", NULL, 80},
        {L"http://example.com/1.txt", L"http://example.com/1.txt", L"http://example.com/1.txt", L"http://example.com/1.txt", L"example.com", L".txt", NULL, L"example.com", NULL, L"/1.txt", NULL, L"http", NULL, 80},
        {L"http://example.com/1..txt", L"http://example.com/1..txt", L"http://example.com/1..txt", L"http://example.com/1..txt", L"example.com", L".txt", NULL, L"example.com", NULL, L"/1..txt", NULL, L"http", NULL, 80},
        {L"http://example.com/1.2.txt", L"http://example.com/1.2.txt", L"http://example.com/1.2.txt", L"http://example.com/1.2.txt", L"example.com", L".txt", NULL, L"example.com", NULL, L"/1.2.txt", NULL, L"http", NULL, 80},
        /* Backslash normalization */
        {L"dummy://a\\b//c\\d?e\\f#g\\h", L"dummy://a\\b//c\\d?e\\f#g\\h", L"dummy://a\\b//c\\d?e\\f#g\\h", L"dummy://a\\b//c\\d?e\\f#g\\h", NULL, NULL, L"#g\\h", L"a\\b", NULL, L"//c\\d", L"?e\\f", L"dummy", NULL, -1},
        {L"http://a\\b//c\\d?e\\f#g\\h", L"http://a\\b//c\\d?e\\f#g\\h", L"http://a/b//c/d?e\\f#g\\h", L"http://a/b//c/d?e\\f#g\\h", NULL, NULL, L"#g\\h", L"a", NULL, L"/b//c/d", L"?e\\f", L"http", NULL, 80},
        {L"file://\\sample\\sample.bundle", L"file://\\sample\\sample.bundle", L"file:///sample/sample.bundle", L"file:///sample/sample.bundle", NULL, L".bundle", NULL, NULL, NULL, L"/sample/sample.bundle", NULL, L"file", NULL, -1},
        /* Dot segments removal */
        {L"http://example.com/.", L"http://example.com/.", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://example.com/..", L"http://example.com/..", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://example.com/...", L"http://example.com/...", L"http://example.com/...", L"http://example.com/...", L"example.com", L".", NULL, L"example.com", NULL, L"/...", NULL, L"http", NULL, 80},
        {L"http://example.com/a/.", L"http://example.com/a/.", L"http://example.com/a/", L"http://example.com/a/", L"example.com", NULL, NULL, L"example.com", NULL, L"/a/", NULL, L"http", NULL, 80},
        {L"http://example.com/a/..", L"http://example.com/a/..", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://example.com/a/b/../../c", L"http://example.com/a/b/../../c", L"http://example.com/c", L"http://example.com/c", L"example.com", NULL, NULL, L"example.com", NULL, L"/c", NULL, L"http", NULL, 80},
        {L"http://example.com/a/b/.././c", L"http://example.com/a/b/.././c", L"http://example.com/a/c", L"http://example.com/a/c", L"example.com", NULL, NULL, L"example.com", NULL, L"/a/c", NULL, L"http", NULL, 80},
        {L"http://example.com/a/b/..", L"http://example.com/a/b/..", L"http://example.com/a/", L"http://example.com/a/", L"example.com", NULL, NULL, L"example.com", NULL, L"/a/", NULL, L"http", NULL, 80},
        {L"http://example.com/a/b/.", L"http://example.com/a/b/.", L"http://example.com/a/b/", L"http://example.com/a/b/", L"example.com", NULL, NULL, L"example.com", NULL, L"/a/b/", NULL, L"http", NULL, 80},
        /* Implicit file scheme */
        {L"a:", L"a:", L"file:///a:", L"file:///a:", NULL, NULL, NULL, NULL, NULL, L"/a:", NULL, L"file", NULL, -1},
        {L"A:", L"A:", L"file:///A:", L"file:///A:", NULL, NULL, NULL, NULL, NULL, L"/A:", NULL, L"file", NULL, -1},
        {L"a:/", L"a:/", L"file:///a:/", L"file:///a:/", NULL, NULL, NULL, NULL, NULL, L"/a:/", NULL, L"file", NULL, -1},
        {L"z:/", L"z:/", L"file:///z:/", L"file:///z:/", NULL, NULL, NULL, NULL, NULL, L"/z:/", NULL, L"file", NULL, -1},
        {L"a://", L"a://", L"file:///a://", L"file:///a://", NULL, NULL, NULL, NULL, NULL, L"/a://", NULL, L"file", NULL, -1},
        {L"a:b/c", L"a:b/c", L"file:///a:b/c", L"file:///a:b/c", NULL, NULL, NULL, NULL, NULL, L"/a:b/c", NULL, L"file", NULL, -1},
        {L"ab:c/d", L"ab:c/d", L"ab:c/d", L"ab:c/d", NULL, NULL, NULL, NULL, NULL, L"c/d", NULL, L"ab", NULL, -1},
        /* White spaces */
        {L"http:// example.com/", L"http:// example.com/", L"http://%20example.com/", L"http://%20example.com/", L"%20example.com", NULL, NULL, L"%20example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://\texample.com/", L"http://example.com/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://\rexample.com/", L"http://example.com/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"http://\nexample.com/", L"http://example.com/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        /* Percent encoding */
        {L"http://example.com/a%20b", L"http://example.com/a%20b", L"http://example.com/a%20b", L"http://example.com/a%20b", L"example.com", NULL, NULL, L"example.com", NULL, L"/a%20b", NULL, L"http", NULL, 80},
        {L"http://example.com/a%2f/b", L"http://example.com/a%2f/b", L"http://example.com/a%2f/b", L"http://example.com/a%2f/b", L"example.com", NULL, NULL, L"example.com", NULL, L"/a%2f/b", NULL, L"http", NULL, 80},
        {L"http://example.com/a%2F/b", L"http://example.com/a%2F/b", L"http://example.com/a%2F/b", L"http://example.com/a%2F/b", L"example.com", NULL, NULL, L"example.com", NULL, L"/a%2F/b", NULL, L"http", NULL, 80},
        {L"http://%FF%FF%FF.com", L"http://%FF%FF%FF.com", L"http://%ff%ff%ff.com/", L"http://%ff%ff%ff.com/", L"%ff%ff%ff.com", NULL, NULL, L"%ff%ff%ff.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"dummy://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"dummy://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"dummy://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"dummy://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"exam ple.com", NULL, L"#frag ment", L"exam ple.com", L"pass word", L"/pa th", L"?qu ery=val ue", L"dummy", L"us er", -1},
        {L"http://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"http://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"http://us%20er:pass%20word@exam%20ple.com/pa%20th?qu ery=val ue#frag ment", L"http://exam%20ple.com/pa%20th?qu ery=val ue#frag ment", L"exam%20ple.com", NULL, L"#frag ment", L"exam%20ple.com", L"pass%20word", L"/pa%20th", L"?qu ery=val ue", L"http", L"us%20er", 80},
        {L"https://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"https://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"https://us%20er:pass%20word@exam%20ple.com/pa%20th?qu ery=val ue#frag ment", L"https://exam%20ple.com/pa%20th?qu ery=val ue#frag ment", L"exam%20ple.com", NULL, L"#frag ment", L"exam%20ple.com", L"pass%20word", L"/pa%20th", L"?qu ery=val ue", L"https", L"us%20er", 443},
        {L"ftp://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"ftp://us er:pass word@exam ple.com/pa th?qu ery=val ue#frag ment", L"ftp://us%20er:pass%20word@exam%20ple.com/pa%20th?qu ery=val ue#frag ment", L"ftp://exam%20ple.com/pa%20th?qu ery=val ue#frag ment", L"exam%20ple.com", NULL, L"#frag ment", L"exam%20ple.com", L"pass%20word", L"/pa%20th", L"?qu ery=val ue", L"ftp", L"us%20er", 21},
        {L"file://a b/c d", L"file://a b/c d", L"file://a%20b/c%20d", L"file://a%20b/c%20d", NULL, NULL, NULL, L"a%20b", NULL, L"/c%20d", NULL, L"file", NULL, -1},
        {L"http://example.com/path/to /resource", L"http://example.com/path/to /resource", L"http://example.com/path/to%20/resource", L"http://example.com/path/to%20/resource", L"example.com", NULL, NULL, L"example.com", NULL, L"/path/to%20/resource", NULL, L"http", NULL, 80},
        /* Unicode */
        {L"http://example.com/\u00e4\u00f6\u00fc", L"http://example.com/\u00e4\u00f6\u00fc", L"http://example.com/\u00e4\u00f6\u00fc", L"http://example.com/\u00e4\u00f6\u00fc", L"example.com", NULL, NULL, L"example.com", NULL, L"/\u00e4\u00f6\u00fc", NULL, L"http", NULL, 80},
        /* Miscellaneous tests */
        {L"HTTP://EXAMPLE.COM/", L"HTTP://EXAMPLE.COM/", L"http://example.com/", L"http://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"http", NULL, 80},
        {L"dummy:", L"dummy:", L"dummy:", L"dummy:", NULL, NULL, NULL, NULL, NULL, NULL, NULL, L"dummy", NULL, -1},
        {L"dummy://example.com", L"dummy://example.com", L"dummy://example.com/", L"dummy://example.com/", L"example.com", NULL, NULL, L"example.com", NULL, L"/", NULL, L"dummy", NULL, -1},
    };
    static const WCHAR *class_name = L"Windows.Foundation.Uri";
    IActivationFactory *activation_factory = NULL;
    IUriRuntimeClassFactory *uri_factory = NULL;
    IUriRuntimeClass *uri_class = NULL;
    IInspectable *inspectable = NULL;
    IPropertyValue *prop_value;
    const WCHAR *buffer;
    INT32 int32_value;
    HSTRING str, uri;
    unsigned int i;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&activation_factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory failed, hr %#lx.\n", hr);
    WindowsDeleteString(str);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w(class_name));
        RoUninitialize();
        return;
    }

    hr = IActivationFactory_QueryInterface(activation_factory, &IID_IUriRuntimeClassFactory, (void **)&uri_factory);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    for (i = 0; i < ARRAY_SIZE(tests); i++)
    {
        winetest_push_context("%s", wine_dbgstr_w(tests[i].src));

        hr = WindowsCreateString(tests[i].src, wcslen(tests[i].src), &uri);
        ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
        hr = IUriRuntimeClassFactory_CreateUri(uri_factory, uri, &uri_class);
        if (tests[i].invalid)
        {
            ok(hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr);
            WindowsDeleteString(uri);
            winetest_pop_context();
            continue;
        }
        else
        {
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
        }

        if (i == 0)
        {
            hr = IUriRuntimeClass_QueryInterface(uri_class, &IID_IInspectable, (void **)&inspectable);
            ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
            ok(uri_class == (void *)inspectable, "QueryInterface IID_IInspectable returned %p, expected %p.\n",
               inspectable, uri_factory);
            IInspectable_Release(inspectable);

            hr = IUriRuntimeClass_QueryInterface(uri_class, &IID_IPropertyValue, (void **)&prop_value);
            ok(hr == E_NOINTERFACE, "Got unexpected hr %#lx.\n", hr);
        }

#define TEST_HSTRING(prop)                                                                         \
    winetest_push_context(#prop);                                                                  \
    str = NULL;                                                                                    \
    hr = IUriRuntimeClass_get_##prop(uri_class, &str);                                             \
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);                                               \
    ok(str != uri, "Expected a different pointer.\n");                                             \
    if (tests[i].prop)                                                                             \
    {                                                                                              \
        ok(!!str, "Expected a valid pointer.\n");                                                  \
        buffer = WindowsGetStringRawBuffer(str, NULL);                                             \
        ok(!wcscmp(buffer, tests[i].prop), "Expected %s, got %s.\n", wine_dbgstr_w(tests[i].prop), \
           debugstr_hstring(str));                                                                 \
        WindowsDeleteString(str);                                                                  \
    }                                                                                              \
    else                                                                                           \
    {                                                                                              \
        ok(!str, "Expected a NULL pointer.\n");                                                    \
    }                                                                                              \
    winetest_pop_context();

#define TEST_INT32(prop)                                                                    \
    winetest_push_context(#prop);                                                           \
    hr = IUriRuntimeClass_get_##prop(uri_class, &int32_value);                              \
    if (tests[i].prop == -1)                                                                \
    {                                                                                       \
        ok(hr == S_FALSE, "Got unexpected hr %#lx.\n", hr);                                 \
    }                                                                                       \
    else                                                                                    \
    {                                                                                       \
        ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);                                    \
        ok(int32_value == tests[i].prop, "Expected " #prop " %d, got %d.\n", tests[i].prop, \
           int32_value);                                                                    \
    }                                                                                       \
    winetest_pop_context();

        TEST_HSTRING(AbsoluteUri)
        TEST_HSTRING(DisplayUri)
        TEST_HSTRING(Domain)
        TEST_HSTRING(Extension)
        TEST_HSTRING(Fragment)
        TEST_HSTRING(Host)
        TEST_HSTRING(Password)
        TEST_HSTRING(Path)
        TEST_HSTRING(Query)
        TEST_HSTRING(RawUri)
        TEST_HSTRING(SchemeName)
        TEST_HSTRING(UserName)
        TEST_INT32(Port)

#undef TEST_INT32
#undef TEST_HSTRING

        IUriRuntimeClass_Release(uri_class);
        WindowsDeleteString(uri);
        winetest_pop_context();
    }

    IUriRuntimeClassFactory_Release(uri_factory);
    IActivationFactory_Release(activation_factory);
    RoUninitialize();
}


static void test_Uri_extended(void)
{
    IActivationFactory *af = NULL;
    IUriRuntimeClassFactory *uri_factory = NULL;
    IUriEscapeStatics *escape_statics = NULL;
    IUriRuntimeClass *u1 = NULL, *u2 = NULL, *u3 = NULL, *combined = NULL;
    IUriRuntimeClassWithAbsoluteCanonicalUri *canon = NULL;
    IStringable *stringable = NULL;
    IAgileObject *agile = NULL;
    IWwwFormUrlDecoderRuntimeClass *decoder = NULL;
    HSTRING s1 = NULL, s2 = NULL, out = NULL, name = NULL;
    TrustLevel trust = FullTrust;
    ULONG iid_count = 0;
    IID *iids = NULL;
    boolean b = FALSE;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "got %#lx\n", hr);

    WindowsCreateString(L"Windows.Foundation.Uri", 22, &name);
    hr = RoGetActivationFactory(name, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(name);
    ok(hr == S_OK, "got %#lx\n", hr);

    hr = IActivationFactory_GetTrustLevel(af, &trust);
    ok(hr == S_OK && trust == BaseTrust, "got %#lx trust %d\n", hr, trust);
    hr = IActivationFactory_QueryInterface(af, &IID_IUriRuntimeClassFactory, (void **)&uri_factory);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(af, &IID_IUriEscapeStatics, (void **)&escape_statics);
    ok(hr == S_OK, "got %#lx\n", hr);
    IActivationFactory_Release(af);

    /* EscapeComponent / UnescapeComponent */
    WindowsCreateString(L"hello world/a+b?c=1&\u00e9", 21, &s1);
    hr = IUriEscapeStatics_EscapeComponent(escape_statics, s1, &out);
    ok(hr == S_OK, "EscapeComponent %#lx\n", hr);
    ok(!wcscmp(WindowsGetStringRawBuffer(out, NULL), L"hello%20world%2Fa%2Bb%3Fc%3D1%26%C3%A9"),
       "got %s\n", debugstr_hstring(out));
    hr = IUriEscapeStatics_UnescapeComponent(escape_statics, out, &s2);
    ok(hr == S_OK, "UnescapeComponent %#lx\n", hr);
    ok(!wcscmp(WindowsGetStringRawBuffer(s2, NULL), L"hello world/a+b?c=1&\u00e9"),
       "roundtrip got %s\n", debugstr_hstring(s2));
    WindowsDeleteString(s1);
    WindowsDeleteString(s2);
    WindowsDeleteString(out);

    /* Literal '+' must NOT become space in UnescapeComponent */
    WindowsCreateString(L"a+b%20c", 7, &s1);
    hr = IUriEscapeStatics_UnescapeComponent(escape_statics, s1, &out);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), L"a+b c"),
       "got %s\n", debugstr_hstring(out));
    WindowsDeleteString(s1);
    WindowsDeleteString(out);

    /* UTF-16 surrogate pair roundtrip and literal surrogate preservation */
    {
        static const WCHAR emoji[] = { 'A', 0xd83d, 0xde00, 'B', 0 };
        WindowsCreateString(emoji, 4, &s1);
        hr = IUriEscapeStatics_EscapeComponent(escape_statics, s1, &out);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), L"A%F0%9F%98%80B"),
           "EscapeComponent surrogate hr %#lx got %s\n", hr, debugstr_hstring(out));
        hr = IUriEscapeStatics_UnescapeComponent(escape_statics, out, &s2);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(s2, NULL), emoji),
           "UnescapeComponent pct-surrogate hr %#lx got %s\n", hr, debugstr_hstring(s2));
        WindowsDeleteString(s2);
        WindowsDeleteString(out);
        hr = IUriEscapeStatics_UnescapeComponent(escape_statics, s1, &out);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), emoji),
           "UnescapeComponent literal surrogate hr %#lx got %s\n", hr, debugstr_hstring(out));
        WindowsDeleteString(s1);
        WindowsDeleteString(out);
    }
    IUriEscapeStatics_Release(escape_statics);

    /* Uri interfaces & methods */
    WindowsCreateString(L"https://Example.COM/a/b/c?foo=bar+baz&k=%C3%A9", 46, &s1);
    WindowsCreateString(L"https://example.com/a/b/c?foo=bar+baz&k=%C3%A9", 46, &s2);
    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, s1, &u1);
    ok(hr == S_OK, "CreateUri %#lx\n", hr);
    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, s2, &u2);
    ok(hr == S_OK, "CreateUri %#lx\n", hr);

    hr = IUriRuntimeClass_QueryInterface(u1, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK, "Uri IAgileObject %#lx\n", hr);
    IAgileObject_Release(agile);

    hr = IUriRuntimeClass_GetTrustLevel(u1, &trust);
    ok(hr == S_OK && trust == BaseTrust, "got %#lx trust %d\n", hr, trust);
    hr = IUriRuntimeClass_GetRuntimeClassName(u1, &out);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), L"Windows.Foundation.Uri"),
       "got class %s\n", debugstr_hstring(out));
    WindowsDeleteString(out);
    hr = IUriRuntimeClass_GetIids(u1, &iid_count, &iids);
    ok(hr == S_OK && iid_count >= 3 && iids != NULL, "GetIids %#lx cnt %lu\n", hr, iid_count);
    CoTaskMemFree(iids);

    /* Equals */
    b = FALSE;
    hr = IUriRuntimeClass_Equals(u1, u2, &b);
    ok(hr == S_OK && b == TRUE, "Equals same %#lx %d\n", hr, b);
    b = TRUE;
    hr = IUriRuntimeClass_Equals(u1, NULL, &b);
    ok(hr == S_OK && b == FALSE, "Equals NULL %#lx %d\n", hr, b);

    /* Suspicious */
    b = TRUE;
    hr = IUriRuntimeClass_get_Suspicious(u1, &b);
    ok(hr == S_OK && b == FALSE, "Suspicious %#lx %d\n", hr, b);

    /* IStringable & IUriRuntimeClassWithAbsoluteCanonicalUri */
    hr = IUriRuntimeClass_QueryInterface(u1, &IID_IStringable, (void **)&stringable);
    ok(hr == S_OK, "QI IStringable %#lx\n", hr);
    hr = IStringable_ToString(stringable, &out);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL),
            L"https://example.com/a/b/c?foo=bar+baz&k=%C3%A9"), "ToString %s\n", debugstr_hstring(out));
    WindowsDeleteString(out);
    IStringable_Release(stringable);

    hr = IUriRuntimeClass_QueryInterface(u1, &IID_IUriRuntimeClassWithAbsoluteCanonicalUri, (void **)&canon);
    ok(hr == S_OK, "QI AbsoluteCanonicalUri %#lx\n", hr);
    hr = IUriRuntimeClassWithAbsoluteCanonicalUri_get_AbsoluteCanonicalUri(canon, &out);
    ok(hr == S_OK && out != NULL, "AbsoluteCanonicalUri %#lx\n", hr);
    WindowsDeleteString(out);
    hr = IUriRuntimeClassWithAbsoluteCanonicalUri_get_DisplayIri(canon, &out);
    ok(hr == S_OK && out != NULL, "DisplayIri %#lx\n", hr);
    WindowsDeleteString(out);
    IUriRuntimeClassWithAbsoluteCanonicalUri_Release(canon);

    /* CombineUri & CreateWithRelativeUri */
    WindowsDeleteString(s2);
    WindowsCreateString(L"../d/e.txt", 10, &s2);
    hr = IUriRuntimeClass_CombineUri(u1, s2, &combined);
    ok(hr == S_OK && combined != NULL, "CombineUri %#lx\n", hr);
    hr = IUriRuntimeClass_get_AbsoluteUri(combined, &out);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), L"https://example.com/a/d/e.txt"),
       "CombineUri got %s\n", debugstr_hstring(out));
    WindowsDeleteString(out);

    hr = IUriRuntimeClassFactory_CreateWithRelativeUri(uri_factory, s1, s2, &u3);
    ok(hr == S_OK && u3 != NULL, "CreateWithRelativeUri %#lx\n", hr);
    b = FALSE;
    hr = IUriRuntimeClass_Equals(combined, u3, &b);
    ok(hr == S_OK && b == TRUE, "CreateWithRelativeUri equals CombineUri %#lx %d\n", hr, b);

    /* QueryParsed */
    hr = IUriRuntimeClass_get_QueryParsed(u1, &decoder);
    ok(hr == S_OK && decoder != NULL, "QueryParsed %#lx\n", hr);
    WindowsCreateString(L"foo", 3, &name);
    hr = IWwwFormUrlDecoderRuntimeClass_GetFirstValueByName(decoder, name, &out);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), L"bar baz"),
       "QueryParsed foo got %s\n", debugstr_hstring(out));
    WindowsDeleteString(out);
    WindowsDeleteString(name);
    WindowsCreateString(L"k", 1, &name);
    hr = IWwwFormUrlDecoderRuntimeClass_GetFirstValueByName(decoder, name, &out);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out, NULL), L"\u00e9"),
       "QueryParsed k got %s\n", debugstr_hstring(out));
    WindowsDeleteString(out);
    WindowsDeleteString(name);
    IWwwFormUrlDecoderRuntimeClass_Release(decoder);

    IUriRuntimeClass_Release(u3);
    IUriRuntimeClass_Release(combined);
    IUriRuntimeClass_Release(u2);
    IUriRuntimeClass_Release(u1);
    WindowsDeleteString(s1);
    WindowsDeleteString(s2);
    IUriRuntimeClassFactory_Release(uri_factory);
    RoUninitialize();
}

static void test_WwwFormUrlDecoder(void)
{
    IActivationFactory *af = NULL;
    IWwwFormUrlDecoderRuntimeClassFactory *factory = NULL;
    IWwwFormUrlDecoderRuntimeClass *decoder = NULL;
    IVectorView_IWwwFormUrlDecoderEntry *vec = NULL;
    IIterable_IWwwFormUrlDecoderEntry *iterable = NULL;
    IIterator_IWwwFormUrlDecoderEntry *iter = NULL;
    IWwwFormUrlDecoderEntry *entry = NULL;
    IAgileObject *agile = NULL;
    HSTRING name = NULL, query = NULL, val = NULL, ename = NULL, eval = NULL;
    UINT32 size = 0;
    boolean has_cur = FALSE;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "got %#lx\n", hr);

    WindowsCreateString(L"Windows.Foundation.WwwFormUrlDecoder", 36, &name);
    hr = RoGetActivationFactory(name, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(name);
    ok(hr == S_OK, "RoGetActivationFactory WwwFormUrlDecoder %#lx\n", hr);

    hr = IActivationFactory_QueryInterface(af, &IID_IWwwFormUrlDecoderRuntimeClassFactory, (void **)&factory);
    ok(hr == S_OK, "got %#lx\n", hr);
    IActivationFactory_Release(af);

    WindowsCreateString(L"?a=1+2&b=%3D&a=second&flag", 26, &query);
    hr = IWwwFormUrlDecoderRuntimeClassFactory_CreateWwwFormUrlDecoder(factory, query, &decoder);
    ok(hr == S_OK && decoder != NULL, "got %#lx\n", hr);
    WindowsDeleteString(query);

    hr = IWwwFormUrlDecoderRuntimeClass_QueryInterface(decoder, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK, "IAgileObject %#lx\n", hr);
    IAgileObject_Release(agile);

    hr = IWwwFormUrlDecoderRuntimeClass_QueryInterface(decoder, &IID_IVectorView_IWwwFormUrlDecoderEntry, (void **)&vec);
    ok(hr == S_OK, "IVectorView %#lx\n", hr);
    hr = IVectorView_IWwwFormUrlDecoderEntry_get_Size(vec, &size);
    ok(hr == S_OK && size == 4, "got size %u hr %#lx\n", size, hr);

    hr = IVectorView_IWwwFormUrlDecoderEntry_GetAt(vec, 1, &entry);
    ok(hr == S_OK, "GetAt(1) %#lx\n", hr);
    IWwwFormUrlDecoderEntry_get_Name(entry, &ename);
    IWwwFormUrlDecoderEntry_get_Value(entry, &eval);
    ok(!wcscmp(WindowsGetStringRawBuffer(ename, NULL), L"b"), "got name %s\n", debugstr_hstring(ename));
    ok(!wcscmp(WindowsGetStringRawBuffer(eval, NULL), L"="), "got val %s\n", debugstr_hstring(eval));
    WindowsDeleteString(ename);
    WindowsDeleteString(eval);
    IWwwFormUrlDecoderEntry_Release(entry);

    hr = IVectorView_IWwwFormUrlDecoderEntry_GetAt(vec, 4, &entry);
    ok(hr == E_BOUNDS, "GetAt(4) got %#lx\n", hr);
    IVectorView_IWwwFormUrlDecoderEntry_Release(vec);

    WindowsCreateString(L"a", 1, &name);
    hr = IWwwFormUrlDecoderRuntimeClass_GetFirstValueByName(decoder, name, &val);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(val, NULL), L"1 2"), "got %s\n", debugstr_hstring(val));
    WindowsDeleteString(val);
    WindowsDeleteString(name);

    WindowsCreateString(L"missing", 7, &name);
    hr = IWwwFormUrlDecoderRuntimeClass_GetFirstValueByName(decoder, name, &val);
    ok(hr == E_INVALIDARG && val == NULL, "missing got %#lx\n", hr);
    WindowsDeleteString(name);

    /* Iterate via IIterable */
    hr = IWwwFormUrlDecoderRuntimeClass_QueryInterface(decoder, &IID_IIterable_IWwwFormUrlDecoderEntry, (void **)&iterable);
    ok(hr == S_OK, "IIterable %#lx\n", hr);
    hr = IIterable_IWwwFormUrlDecoderEntry_First(iterable, &iter);
    ok(hr == S_OK, "First %#lx\n", hr);
    size = 0;
    IIterator_IWwwFormUrlDecoderEntry_get_HasCurrent(iter, &has_cur);
    while (has_cur)
    {
        hr = IIterator_IWwwFormUrlDecoderEntry_get_Current(iter, &entry);
        ok(hr == S_OK, "Current %#lx\n", hr);
        IWwwFormUrlDecoderEntry_Release(entry);
        size++;
        IIterator_IWwwFormUrlDecoderEntry_MoveNext(iter, &has_cur);
    }
    ok(size == 4, "iterated %u\n", size);
    IIterator_IWwwFormUrlDecoderEntry_Release(iter);
    IIterable_IWwwFormUrlDecoderEntry_Release(iterable);
    IWwwFormUrlDecoderRuntimeClass_Release(decoder);

    /* Empty query */
    hr = IWwwFormUrlDecoderRuntimeClassFactory_CreateWwwFormUrlDecoder(factory, NULL, &decoder);
    ok(hr == S_OK, "empty query %#lx\n", hr);
    IWwwFormUrlDecoderRuntimeClass_QueryInterface(decoder, &IID_IVectorView_IWwwFormUrlDecoderEntry, (void **)&vec);
    IVectorView_IWwwFormUrlDecoderEntry_get_Size(vec, &size);
    ok(size == 0, "empty size %u\n", size);
    IVectorView_IWwwFormUrlDecoderEntry_Release(vec);
    IWwwFormUrlDecoderRuntimeClass_Release(decoder);

    IWwwFormUrlDecoderRuntimeClassFactory_Release(factory);
    RoUninitialize();
}

START_TEST(iertutil)
{
    test_IUriRuntimeClassFactory();
    test_IUriRuntimeClass();
    test_Uri_extended();
    test_WwwFormUrlDecoder();
}
