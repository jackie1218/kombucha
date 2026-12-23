/*
 * Tests for Windows.Data.Xml
 *
 * Copyright 2026 Vibhav Pant for CodeWeavers
 * Copyright 2026 Wine contributors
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

#include <windows.h>
#include <ole2.h>

#include <initguid.h>
#include <roapi.h>
#include <winstring.h>

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Data_Xml_Dom
#include <windows.data.xml.dom.h>

#include <wine/test.h>

#define check_interface(a, b, c) check_interface_(__LINE__, a, b, c)
static void check_interface_(unsigned int line, void *iface_ptr, REFIID iid, BOOL supported)
{
    IUnknown *iface = iface_ptr;
    HRESULT hr, expected_hr;
    IUnknown *unk;

    expected_hr = supported ? S_OK : E_NOINTERFACE;

    hr = IUnknown_QueryInterface(iface, iid, (void **)&unk);
    ok_(__FILE__, line)(hr == expected_hr, "Got hr %#lx, expected %#lx.\n", hr, expected_hr);
    if (SUCCEEDED(hr))
        IUnknown_Release(unk);
}

static void test_IXmlDocumentStatics(void)
{
    static const WCHAR *doc_class_name = RuntimeClass_Windows_Data_Xml_Dom_XmlDocument;

    IActivationFactory *factory;
    HSTRING_HEADER hdr;
    IInspectable *doc;
    HSTRING str;
    HRESULT hr;

    WindowsCreateStringReference(doc_class_name, wcslen(doc_class_name), &hdr, &str);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping.\n", debugstr_w(doc_class_name));
        return;
    }

    check_interface(factory, &IID_IUnknown, TRUE);
    check_interface(factory, &IID_IInspectable, TRUE);
    check_interface(factory, &IID_IAgileObject, TRUE);
    check_interface(factory, &IID_IXmlDocumentStatics, TRUE);

    hr = IActivationFactory_ActivateInstance(factory, &doc);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);

    check_interface(doc, &IID_IUnknown, TRUE);
    check_interface(doc, &IID_IAgileObject, TRUE);
    check_interface(doc, &IID_IXmlDocument, TRUE);
    check_interface(doc, &IID_IXmlDocumentIO, TRUE);
    check_interface(doc, &IID_IXmlDocumentIO2, TRUE);
    check_interface(doc, &IID_IXmlNode, TRUE);
    check_interface(doc, &IID_IXmlNodeSelector, TRUE);
    check_interface(doc, &IID_IXmlNodeSerializer, TRUE);

    IInspectable_Release(doc);
    IActivationFactory_Release(factory);
}

static void test_CreateAttributeNS(void)
{
    static const WCHAR *doc_class_name = RuntimeClass_Windows_Data_Xml_Dom_XmlDocument;
    IInspectable *object;
    IXmlAttribute *attr;
    HSTRING_HEADER hdr;
    IXmlDocument *doc;
    HSTRING str;
    HRESULT hr;

    WindowsCreateStringReference(doc_class_name, wcslen(doc_class_name), &hdr, &str);
    hr = RoActivateInstance(str, (IInspectable **)&object);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping.\n", debugstr_w(doc_class_name));
        return;
    }

    hr = IInspectable_QueryInterface(object, &IID_IXmlDocument, (void **)&doc);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    IInspectable_Release(object);

    attr = (void *)0x1;
    hr = IXmlDocument_CreateAttributeNS(doc, NULL, NULL, &attr);
    ok(hr == E_INVALIDARG, "Unexpected hr %#lx.\n", hr);
    ok(!attr, "Unexpected value %p.\n", attr);

    WindowsCreateStringReference(L"foo", wcslen(L"foo"), &hdr, &str);
    hr = IXmlDocument_CreateAttributeNS(doc, NULL, str, &attr);
    ok(hr == S_OK, "Unexpected hr %#lx.\n", hr);
    check_interface(attr, &IID_IUnknown, TRUE);
    check_interface(attr, &IID_IInspectable, TRUE);
    check_interface(attr, &IID_IAgileObject, TRUE);
    check_interface(attr, &IID_IXmlNode, TRUE);
    check_interface(attr, &IID_IXmlNodeSelector, TRUE);
    check_interface(attr, &IID_IXmlNodeSerializer, TRUE);
    IXmlAttribute_Release(attr);

    IXmlDocument_Release(doc);
}

static void test_XmlLoadSettings(void)
{
    static const WCHAR *settings_class = RuntimeClass_Windows_Data_Xml_Dom_XmlLoadSettings;
    IInspectable *obj = NULL;
    IXmlLoadSettings *settings = NULL;
    HSTRING_HEADER hdr;
    HSTRING hclass;
    UINT32 depth = 0;
    boolean bval = FALSE;
    HRESULT hr;

    WindowsCreateStringReference(settings_class, wcslen(settings_class), &hdr, &hclass);
    hr = RoActivateInstance(hclass, &obj);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s not registered, skipping.\n", debugstr_w(settings_class));
        return;
    }

    hr = IInspectable_QueryInterface(obj, &IID_IXmlLoadSettings, (void **)&settings);
    IInspectable_Release(obj);
    ok(hr == S_OK && settings != NULL, "QI IXmlLoadSettings got %#lx\n", hr);

    hr = IXmlLoadSettings_get_MaxElementDepth(settings, &depth);
    ok(hr == S_OK && depth == 256, "default MaxElementDepth got %u\n", depth);
    hr = IXmlLoadSettings_get_ProhibitDtd(settings, &bval);
    ok(hr == S_OK && bval == TRUE, "default ProhibitDtd got %d\n", bval);
    hr = IXmlLoadSettings_get_ResolveExternals(settings, &bval);
    ok(hr == S_OK && bval == FALSE, "default ResolveExternals got %d\n", bval);
    hr = IXmlLoadSettings_get_ValidateOnParse(settings, &bval);
    ok(hr == S_OK && bval == FALSE, "default ValidateOnParse got %d\n", bval);
    hr = IXmlLoadSettings_get_ElementContentWhiteSpace(settings, &bval);
    ok(hr == S_OK && bval == TRUE, "default ElementContentWhiteSpace got %d\n", bval);

    hr = IXmlLoadSettings_put_MaxElementDepth(settings, 64);
    ok(hr == S_OK, "put_MaxElementDepth got %#lx\n", hr);
    hr = IXmlLoadSettings_get_MaxElementDepth(settings, &depth);
    ok(hr == S_OK && depth == 64, "updated MaxElementDepth got %u\n", depth);

    IXmlLoadSettings_Release(settings);
}

static void test_XmlDocument_DOM_operations(void)
{
    static const WCHAR *doc_class_name = RuntimeClass_Windows_Data_Xml_Dom_XmlDocument;
    static const WCHAR *sample_xml = L"<toast launch=\"app\"><visual><binding template=\"ToastGeneric\"><text>Hello</text><text>World</text></binding></visual></toast>";
    IInspectable *obj = NULL;
    IXmlDocument *doc = NULL;
    IXmlDocumentIO *doc_io = NULL;
    IXmlNodeSelector *selector = NULL;
    IXmlNodeSerializer *serializer = NULL;
    IXmlElement *root = NULL, *new_elem = NULL;
    IXmlNode *found_node = NULL, *appended = NULL;
    IXmlNodeList *nodes = NULL;
    IVectorView_IXmlNode *view = NULL;
    IIterable_IXmlNode *iterable = NULL;
    IIterator_IXmlNode *iter = NULL;
    IXmlNamedNodeMap *attrs = NULL;
    IXmlText *txt = NULL;
    IXmlComment *comm = NULL;
    IXmlCDataSection *cdata = NULL;
    HSTRING_HEADER hdr;
    HSTRING hclass, hxml, hstr, hout = NULL;
    UINT32 len = 0, size = 0;
    boolean has_cur = FALSE;
    HRESULT hr;

    WindowsCreateStringReference(doc_class_name, wcslen(doc_class_name), &hdr, &hclass);
    hr = RoActivateInstance(hclass, &obj);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
        return;

    hr = IInspectable_QueryInterface(obj, &IID_IXmlDocument, (void **)&doc);
    ok(hr == S_OK, "QI IXmlDocument got %#lx\n", hr);
    hr = IInspectable_QueryInterface(obj, &IID_IXmlDocumentIO, (void **)&doc_io);
    ok(hr == S_OK, "QI IXmlDocumentIO got %#lx\n", hr);
    hr = IInspectable_QueryInterface(obj, &IID_IXmlNodeSelector, (void **)&selector);
    ok(hr == S_OK, "QI IXmlNodeSelector got %#lx\n", hr);
    hr = IInspectable_QueryInterface(obj, &IID_IXmlNodeSerializer, (void **)&serializer);
    ok(hr == S_OK, "QI IXmlNodeSerializer got %#lx\n", hr);
    IInspectable_Release(obj);

    /* Malformed XML should fail */
    WindowsCreateStringReference(L"<unclosed>", 10, &hdr, &hxml);
    hr = IXmlDocumentIO_LoadXml(doc_io, hxml);
    ok(FAILED(hr), "expected malformed XML failure, got %#lx\n", hr);

    /* Valid XML */
    WindowsCreateStringReference(sample_xml, wcslen(sample_xml), &hdr, &hxml);
    hr = IXmlDocumentIO_LoadXml(doc_io, hxml);
    ok(hr == S_OK, "LoadXml got %#lx\n", hr);

    hr = IXmlDocument_get_DocumentElement(doc, &root);
    ok(hr == S_OK && root != NULL, "get_DocumentElement got %#lx\n", hr);
    hr = IXmlElement_get_TagName(root, &hout);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hout, NULL), L"toast"), "TagName mismatch\n");
    WindowsDeleteString(hout);

    WindowsCreateStringReference(L"launch", 6, &hdr, &hstr);
    hr = IXmlElement_GetAttribute(root, hstr, &hout);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hout, NULL), L"app"), "GetAttribute mismatch\n");
    WindowsDeleteString(hout);

    /* Attributes NamedNodeMap */
    hr = IXmlElement_QueryInterface(root, &IID_IXmlNode, (void **)&found_node);
    ok(hr == S_OK, "QI IXmlNode got %#lx\n", hr);
    hr = IXmlNode_get_Attributes(found_node, &attrs);
    ok(hr == S_OK && attrs != NULL, "get_Attributes got %#lx\n", hr);
    hr = IXmlNamedNodeMap_get_Length(attrs, &len);
    ok(hr == S_OK && len == 1, "attrs length got %u\n", len);
    IXmlNamedNodeMap_Release(attrs);
    IXmlNode_Release(found_node);
    found_node = NULL;

    /* XPath SelectSingleNode & SelectNodes + IVectorView + IIterable */
    WindowsCreateStringReference(L"//text", 6, &hdr, &hstr);
    hr = IXmlNodeSelector_SelectNodes(selector, hstr, &nodes);
    ok(hr == S_OK && nodes != NULL, "SelectNodes got %#lx\n", hr);
    hr = IXmlNodeList_get_Length(nodes, &len);
    ok(hr == S_OK && len == 2, "SelectNodes len got %u\n", len);

    hr = IXmlNodeList_QueryInterface(nodes, &IID_IVectorView_IXmlNode, (void **)&view);
    ok(hr == S_OK, "QI IVectorView got %#lx\n", hr);
    hr = IVectorView_IXmlNode_get_Size(view, &size);
    ok(hr == S_OK && size == 2, "IVectorView size got %u\n", size);
    IVectorView_IXmlNode_Release(view);

    hr = IXmlNodeList_QueryInterface(nodes, &IID_IIterable_IXmlNode, (void **)&iterable);
    ok(hr == S_OK, "QI IIterable got %#lx\n", hr);
    hr = IIterable_IXmlNode_First(iterable, &iter);
    ok(hr == S_OK && iter != NULL, "First got %#lx\n", hr);
    hr = IIterator_IXmlNode_get_HasCurrent(iter, &has_cur);
    ok(hr == S_OK && has_cur, "HasCurrent got %d\n", has_cur);
    IIterator_IXmlNode_Release(iter);
    IIterable_IXmlNode_Release(iterable);
    IXmlNodeList_Release(nodes);

    WindowsCreateStringReference(L"//text[1]", 9, &hdr, &hstr);
    hr = IXmlNodeSelector_SelectSingleNode(selector, hstr, &found_node);
    ok(hr == S_OK && found_node != NULL, "SelectSingleNode got %#lx\n", hr);
    if (found_node)
    {
        IXmlNodeSerializer *nser = NULL;
        hr = IXmlNode_QueryInterface(found_node, &IID_IXmlNodeSerializer, (void **)&nser);
        ok(hr == S_OK, "QI IXmlNodeSerializer got %#lx\n", hr);
        hr = IXmlNodeSerializer_get_InnerText(nser, &hout);
        ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hout, NULL), L"Hello"), "InnerText mismatch\n");
        WindowsDeleteString(hout);
        IXmlNodeSerializer_Release(nser);
        IXmlNode_Release(found_node);
    }

    /* CreateElement, CreateTextNode, CreateComment, CreateCDataSection, AppendChild, GetXml */
    WindowsCreateStringReference(L"extra", 5, &hdr, &hstr);
    hr = IXmlDocument_CreateElement(doc, hstr, &new_elem);
    ok(hr == S_OK && new_elem != NULL, "CreateElement got %#lx\n", hr);
    hr = IXmlDocument_CreateTextNode(doc, hstr, &txt);
    ok(hr == S_OK && txt != NULL, "CreateTextNode got %#lx\n", hr);
    hr = IXmlDocument_CreateComment(doc, hstr, &comm);
    ok(hr == S_OK && comm != NULL, "CreateComment got %#lx\n", hr);
    hr = IXmlDocument_CreateCDataSection(doc, hstr, &cdata);
    ok(hr == S_OK && cdata != NULL, "CreateCDataSection got %#lx\n", hr);

    {
        IXmlNode *root_node = NULL, *elem_node = NULL;
        IXmlElement_QueryInterface(root, &IID_IXmlNode, (void **)&root_node);
        IXmlElement_QueryInterface(new_elem, &IID_IXmlNode, (void **)&elem_node);
        hr = IXmlNode_AppendChild(root_node, elem_node, &appended);
        ok(hr == S_OK && appended != NULL, "AppendChild got %#lx\n", hr);
        if (appended) IXmlNode_Release(appended);
        IXmlNode_Release(elem_node);
        IXmlNode_Release(root_node);
    }

    hr = IXmlNodeSerializer_GetXml(serializer, &hout);
    ok(hr == S_OK && wcsstr(WindowsGetStringRawBuffer(hout, NULL), L"<extra") != NULL, "GetXml missing <extra\n");
    WindowsDeleteString(hout);

    IXmlCDataSection_Release(cdata);
    IXmlComment_Release(comm);
    IXmlText_Release(txt);
    IXmlElement_Release(new_elem);
    IXmlElement_Release(root);
    IXmlNodeSerializer_Release(serializer);
    IXmlNodeSelector_Release(selector);
    IXmlDocumentIO_Release(doc_io);
    IXmlDocument_Release(doc);
}

START_TEST(winrt)
{
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize() failed: %#lx.\n", hr);

    test_IXmlDocumentStatics();
    test_CreateAttributeNS();
    test_XmlLoadSettings();
    test_XmlDocument_DOM_operations();

    RoUninitialize();
}
