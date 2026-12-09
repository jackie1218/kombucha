/* Unit test suite for ncrypt.dll
 *
 * Copyright 2021 Santino Mazza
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

#include <stdarg.h>
#include <stdio.h>
#include <windef.h>
#include <winbase.h>
#include <winreg.h>
#include <ncrypt.h>
#include <ncryptprotect.h>
#include <bcrypt.h>

#include "wine/test.h"

static UCHAR rsa_key_blob[] = {
    0x52, 0x53, 0x41, 0x31, 0x00, 0x04, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0xc7, 0x8f, 0xac, 0x2a, 0xce, 0xbf, 0xc9, 0x6c, 0x7b,
    0x85, 0x74, 0x71, 0xbb, 0xff, 0xbb, 0x9b, 0x20, 0x03, 0x79, 0x17, 0x34,
    0xe7, 0x26, 0x91, 0x5c, 0x1f, 0x1b, 0x03, 0x3d, 0x46, 0xdf, 0xb6, 0xf2,
    0x10, 0x55, 0xf0, 0x39, 0x55, 0x0a, 0xe3, 0x9c, 0x0c, 0x63, 0xc2, 0x14,
    0x03, 0x94, 0x51, 0x0d, 0xb4, 0x22, 0x09, 0xf2, 0x5c, 0xb2, 0xd1, 0xc3,
    0xac, 0x6f, 0xa8, 0xc4, 0xac, 0xb8, 0xbc, 0x59, 0xe7, 0xed, 0x77, 0x6e,
    0xb1, 0x80, 0x58, 0x7d, 0xb2, 0x94, 0x46, 0xe5, 0x00, 0xe2, 0xb7, 0x33,
    0x48, 0x7a, 0xd3, 0x78, 0xe9, 0x26, 0x01, 0xc7, 0x00, 0x7b, 0x41, 0x6d,
    0x94, 0x3a, 0xe1, 0x50, 0x2b, 0x9f, 0x6b, 0x1c, 0x08, 0xa3, 0xfc, 0x0a,
    0x44, 0x81, 0x09, 0x41, 0x80, 0x23, 0x7b, 0xf6, 0x3f, 0xaf, 0x91, 0xa1,
    0x87, 0x75, 0x33, 0x15, 0xb8, 0xde, 0x32, 0x30, 0xb4, 0x5e, 0xfd};

static UCHAR rsa_private_key_blob[] = {
    0x52, 0x53, 0x41, 0x32, 0x00, 0x04, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0xaf, 0xc0, 0x68, 0x21, 0x76, 0xd7, 0x46, 0xf8, 0x23,
    0x78, 0x94, 0x22, 0xa3, 0x0f, 0x4e, 0xe8, 0xc6, 0x6a, 0x33, 0xdc, 0xbf,
    0x44, 0x6c, 0xb6, 0x95, 0x17, 0x78, 0x1e, 0x75, 0xca, 0xdc, 0x66, 0xe4,
    0x87, 0xbe, 0x91, 0xbf, 0xb3, 0xc0, 0xa5, 0x16, 0xa1, 0xb7, 0xfe, 0x4c,
    0x67, 0xaa, 0x03, 0x38, 0xe7, 0x13, 0x65, 0xfb, 0xb6, 0x4c, 0x52, 0x29,
    0xa4, 0xc4, 0x92, 0x34, 0xcd, 0x81, 0xa5, 0x0b, 0x7f, 0x5f, 0x56, 0xbf,
    0xa7, 0xf8, 0xec, 0x9a, 0xe7, 0xb3, 0x93, 0xba, 0x00, 0xe9, 0x48, 0x7a,
    0xf7, 0x04, 0x65, 0xa3, 0x14, 0x8d, 0x08, 0x78, 0xd8, 0x16, 0x5e, 0x82,
    0xeb, 0xd8, 0xea, 0x3c, 0xec, 0xcc, 0x64, 0x47, 0x97, 0x69, 0x43, 0x17,
    0x5d, 0x25, 0xd9, 0xb8, 0xdf, 0xfc, 0x80, 0x16, 0xbe, 0xbb, 0xa8, 0xe4,
    0xbf, 0x6a, 0x2f, 0xea, 0x9c, 0xe5, 0x58, 0x8a, 0xf4, 0x2b, 0xe5, 0xcf,
    0x67, 0x26, 0xe2, 0xeb, 0x92, 0x88, 0xde, 0x52, 0xee, 0x43, 0x44, 0x14,
    0x6d, 0xf7, 0x46, 0x9c, 0x87, 0xa8, 0x96, 0x85, 0xda, 0x19, 0xc3, 0x57,
    0x95, 0x09, 0x8d, 0xa2, 0x4e, 0xcd, 0x84, 0x67, 0x8e, 0x2c, 0x2d, 0x16,
    0xb0, 0xb4, 0xb4, 0x66, 0xcc, 0x7b, 0x7f, 0xaa, 0x2b, 0x14, 0x17, 0x4c,
    0x68, 0x4a, 0xa2, 0xd3, 0xfc, 0xe0, 0xb9, 0xcd, 0xa4, 0xbb, 0x44, 0x0b,
    0x84, 0xa7, 0x13, 0xd8, 0xee, 0xae, 0x8e, 0xdb, 0x0b, 0xd3, 0xc5, 0xc5,
    0x3b, 0xfd, 0x6c, 0xb0, 0x92, 0x14, 0xf0, 0x7b, 0xa7, 0x37, 0xd6, 0x21,
    0x73, 0x5d, 0x80, 0x9a, 0x49, 0x71, 0x2f, 0xc9, 0x05, 0xa5, 0x74, 0x81,
    0xc9, 0xd5, 0x2a, 0x6a, 0x7f, 0xe8, 0x8e, 0xa9, 0x7b, 0x79, 0x9e, 0x46,
    0x51, 0xe7, 0x08, 0xa1, 0x75, 0x51, 0x75, 0x7a, 0x4a, 0x43, 0x0e, 0x5b,
    0x5a, 0xb8, 0x1b, 0xa3, 0x85, 0x68, 0x27};

static UCHAR rsa_full_private_key_blob[] = {
    0x52, 0x53, 0x41, 0x33, 0x00, 0x04, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0xbb, 0x49, 0x0d, 0x3f, 0xfa, 0x15, 0x1a, 0xd7, 0xd4,
    0x7e, 0x51, 0xe7, 0x7f, 0xaf, 0xbb, 0x63, 0x8e, 0x88, 0x71, 0x8c, 0x67,
    0x91, 0xb0, 0x6b, 0xd2, 0x4f, 0x58, 0xb4, 0xd7, 0xdd, 0xcb, 0xa8, 0xc0,
    0x0c, 0xf5, 0x41, 0xfd, 0x28, 0xdf, 0xb9, 0x0d, 0x4e, 0x22, 0x24, 0x37,
    0xa5, 0xae, 0x3c, 0x9a, 0xbf, 0xae, 0x8f, 0xd9, 0xc1, 0x30, 0x87, 0x71,
    0xee, 0x5a, 0x2b, 0xfc, 0x2d, 0x5b, 0xf6, 0xe7, 0xf1, 0x69, 0xf2, 0x94,
    0x47, 0x55, 0x6e, 0xca, 0x4f, 0x66, 0xba, 0x82, 0xbb, 0x98, 0x09, 0xd0,
    0x3b, 0x8e, 0x30, 0x20, 0x0e, 0x8f, 0x44, 0xc8, 0x8d, 0xfd, 0x06, 0x65,
    0x6d, 0x7a, 0xbb, 0x0d, 0xad, 0x5c, 0x3f, 0xc5, 0x7c, 0x57, 0x0a, 0x3b,
    0x21, 0x54, 0x3e, 0xd1, 0x54, 0x07, 0x40, 0xbb, 0x85, 0x78, 0x55, 0x47,
    0x2a, 0x06, 0xbd, 0x81, 0xa7, 0x77, 0x32, 0x37, 0x56, 0x3c, 0x49, 0xf2,
    0x68, 0x32, 0x44, 0x8c, 0x6a, 0x0b, 0xfa, 0xa4, 0x66, 0xc9, 0xcc, 0x54,
    0xab, 0xb3, 0x90, 0x65, 0xce, 0x43, 0xba, 0xcd, 0xc1, 0x6a, 0x8a, 0x1b,
    0xdc, 0x16, 0x8f, 0xea, 0xf0, 0x25, 0x74, 0x6d, 0xc4, 0x84, 0x73, 0xc7,
    0xc9, 0x38, 0xa9, 0x59, 0x5b, 0xaf, 0x59, 0x9e, 0x2f, 0x56, 0x75, 0x30,
    0xc4, 0x5e, 0x80, 0x9b, 0x0b, 0x80, 0xc2, 0x5d, 0x2c, 0xb1, 0xd7, 0x65,
    0xd6, 0x7f, 0x2b, 0xc5, 0xc9, 0x92, 0x89, 0xa4, 0x83, 0x7c, 0xb2, 0x48,
    0xa2, 0x25, 0x4e, 0x8a, 0x59, 0x91, 0xbc, 0x53, 0x88, 0xa8, 0x51, 0x5d,
    0x19, 0xed, 0x5d, 0x5e, 0xde, 0x42, 0x09, 0xd7, 0x41, 0x1a, 0x3b, 0xa5,
    0xfc, 0x51, 0x7b, 0x93, 0x1e, 0x11, 0x18, 0xa0, 0x64, 0x89, 0xd5, 0x91,
    0xdf, 0x79, 0xed, 0x89, 0x49, 0x5c, 0x7d, 0x5f, 0x85, 0x54, 0x7c, 0x4d,
    0xcb, 0x8f, 0x0e, 0xbb, 0x01, 0x18, 0x5b, 0x46, 0x89, 0x27, 0x47, 0x67,
    0x0c, 0x5c, 0x9b, 0xfc, 0x46, 0xa4, 0xa5, 0xbe, 0x65, 0x90, 0x04, 0x8e,
    0x7b, 0x2c, 0x9e, 0x28, 0xcd, 0x05, 0x31, 0x56, 0xd5, 0xfe, 0x02, 0xb6,
    0xbc, 0x56, 0x49, 0xc0, 0xbf, 0x14, 0x43, 0x94, 0x78, 0xea, 0xf1, 0xec,
    0x3c, 0x8f, 0x93, 0xa6, 0x41, 0xe4, 0x08, 0x89, 0xbe, 0x3a, 0x39, 0x75,
    0xe4, 0x2c, 0xfd, 0x61, 0x9b, 0x65, 0xcc, 0x65, 0xa7, 0xba, 0xad, 0x15,
    0x46, 0xcb, 0xd6, 0xb6, 0xb5, 0xd6, 0x52, 0x2f, 0x72, 0x11, 0xe5, 0x53,
    0x08, 0xb3, 0x9e, 0xb8, 0xb5, 0xb8, 0xb5, 0x97, 0xf8, 0x54, 0x0a, 0x79,
    0x4c, 0x1b, 0x7a, 0x87, 0x87, 0x5f, 0x55, 0x0f, 0x54, 0x07, 0x47, 0xed,
    0xd9, 0x8c, 0x29, 0x44, 0x07, 0xcc, 0xb4, 0x06, 0xcf, 0x2d, 0x84, 0x9a,
    0x02, 0x24, 0x4a, 0xf0, 0x5d, 0x9d, 0x6b, 0x09, 0xcb, 0x5e, 0x06, 0x4d,
    0xa3, 0x9e, 0x85, 0x38, 0x89, 0xf4, 0x44, 0xbd, 0x4a, 0xe3, 0x2e, 0x3c,
    0x74, 0x5c, 0xad, 0xc3, 0x17, 0x6b, 0x84, 0x24, 0x94, 0xcd, 0xa1, 0x21,
    0xec, 0x0a, 0x4c, 0x66, 0x38, 0x95, 0xc1, 0x64, 0x78, 0xf5, 0x12, 0x46,
    0x58, 0x7f, 0x8a, 0x3f, 0xce, 0xda, 0x9b, 0x7e, 0xa5, 0xe4, 0xbe, 0x9c,
    0x15, 0xd4, 0xb0, 0x84, 0xf0, 0xed, 0x94, 0x37, 0x71, 0x41, 0xbe, 0x9a,
    0x02, 0x02, 0xd9, 0xc2, 0xaf, 0x44, 0x32, 0x6d, 0xcd, 0xee, 0xce, 0xcb,
    0xb9, 0x03, 0xfb, 0xf6, 0xc1, 0xf9, 0x13, 0x59, 0x71, 0x96, 0xd4, 0x50,
    0x04, 0xff, 0x4d, 0xea, 0x8b, 0x28, 0x7c, 0x8e, 0xd9, 0xa6, 0x90, 0xa0,
    0xdf, 0x91, 0x40, 0x67, 0x19, 0x31, 0xd2, 0x76, 0xb3, 0x38, 0x38, 0x2e,
    0xec, 0xd8, 0x67, 0x93, 0x98, 0xb8, 0x07, 0x20, 0x53, 0xb1, 0xec, 0xf5,
    0x26, 0xa7, 0x65, 0x42, 0x0f, 0x15, 0x1f, 0x24, 0xc3, 0x13, 0x5f, 0x35,
    0x97, 0x8f, 0x23, 0x3e, 0x7c, 0xaf, 0xe8, 0x19, 0xeb, 0xee, 0xc6, 0xd2,
    0x1d, 0x5b, 0x75, 0x31, 0xae, 0xea, 0xc1, 0x5a, 0x49, 0xa4, 0xf4, 0x37,
    0x65, 0x16, 0xc9, 0xfb, 0x0a, 0x9d, 0x33, 0x5a, 0x44, 0xaa, 0x9b, 0x0b,
    0x62, 0x48, 0x5f, 0x4c, 0xb5, 0xba, 0x3f, 0xf7, 0xb5, 0xb4, 0xed, 0x84,
    0xbe, 0xc7, 0x6c, 0x1f, 0xa4, 0xd1, 0xb8, 0x23, 0xf6, 0xa6, 0x47, 0x06,
    0x09, 0x4a, 0x61};

static UCHAR rsa_key_blob_with_invalid_bit_length[] = {
    0x52, 0x53, 0x41, 0x31, 0x00, 0x03, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0xc7, 0x8f, 0xac, 0x2a, 0xce, 0xbf, 0xc9, 0x6c, 0x7b,
    0x85, 0x74, 0x71, 0xbb, 0xff, 0xbb, 0x9b, 0x20, 0x03, 0x79, 0x17, 0x34,
    0xe7, 0x26, 0x91, 0x5c, 0x1f, 0x1b, 0x03, 0x3d, 0x46, 0xdf, 0xb6, 0xf2,
    0x10, 0x55, 0xf0, 0x39, 0x55, 0x0a, 0xe3, 0x9c, 0x0c, 0x63, 0xc2, 0x14,
    0x03, 0x94, 0x51, 0x0d, 0xb4, 0x22, 0x09, 0xf2, 0x5c, 0xb2, 0xd1, 0xc3,
    0xac, 0x6f, 0xa8, 0xc4, 0xac, 0xb8, 0xbc, 0x59, 0xe7, 0xed, 0x77, 0x6e,
    0xb1, 0x80, 0x58, 0x7d, 0xb2, 0x94, 0x46, 0xe5, 0x00, 0xe2, 0xb7, 0x33,
    0x48, 0x7a, 0xd3, 0x78, 0xe9, 0x26, 0x01, 0xc7, 0x00, 0x7b, 0x41, 0x6d,
    0x94, 0x3a, 0xe1, 0x50, 0x2b, 0x9f, 0x6b, 0x1c, 0x08, 0xa3, 0xfc, 0x0a,
    0x44, 0x81, 0x09, 0x41, 0x80, 0x23, 0x7b, 0xf6, 0x3f, 0xaf, 0x91, 0xa1,
    0x87, 0x75, 0x33, 0x15, 0xb8, 0xde, 0x32, 0x30, 0xb4, 0x5e, 0xfd};

static UCHAR rsa_key_blob_with_invalid_publicexp_size[] = {
    0x52, 0x53, 0x41, 0x31, 0x00, 0x04, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0xc7, 0x8f, 0xac, 0x2a, 0xce, 0xbf, 0xc9, 0x6c, 0x7b,
    0x85, 0x74, 0x71, 0xbb, 0xff, 0xbb, 0x9b, 0x20, 0x03, 0x79, 0x17, 0x34,
    0xe7, 0x26, 0x91, 0x5c, 0x1f, 0x1b, 0x03, 0x3d, 0x46, 0xdf, 0xb6, 0xf2,
    0x10, 0x55, 0xf0, 0x39, 0x55, 0x0a, 0xe3, 0x9c, 0x0c, 0x63, 0xc2, 0x14,
    0x03, 0x94, 0x51, 0x0d, 0xb4, 0x22, 0x09, 0xf2, 0x5c, 0xb2, 0xd1, 0xc3,
    0xac, 0x6f, 0xa8, 0xc4, 0xac, 0xb8, 0xbc, 0x59, 0xe7, 0xed, 0x77, 0x6e,
    0xb1, 0x80, 0x58, 0x7d, 0xb2, 0x94, 0x46, 0xe5, 0x00, 0xe2, 0xb7, 0x33,
    0x48, 0x7a, 0xd3, 0x78, 0xe9, 0x26, 0x01, 0xc7, 0x00, 0x7b, 0x41, 0x6d,
    0x94, 0x3a, 0xe1, 0x50, 0x2b, 0x9f, 0x6b, 0x1c, 0x08, 0xa3, 0xfc, 0x0a,
    0x44, 0x81, 0x09, 0x41, 0x80, 0x23, 0x7b, 0xf6, 0x3f, 0xaf, 0x91, 0xa1,
    0x87, 0x75, 0x33, 0x15, 0xb8, 0xde, 0x32, 0x30, 0xb4, 0x5e, 0xfd};

/* RSA public key with invalid magic value. */
static UCHAR invalid_rsa_key_blob[] = {
    0x75, 0x59, 0x41, 0x31, 0x00, 0x04, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x01, 0xc7, 0x8f, 0xac, 0x2a, 0xce, 0xbf, 0xc9, 0x6c, 0x7b,
    0x85, 0x74, 0x71, 0xbb, 0xff, 0xbb, 0x9b, 0x20, 0x03, 0x79, 0x17, 0x34,
    0xe7, 0x26, 0x91, 0x5c, 0x1f, 0x1b, 0x03, 0x3d, 0x46, 0xdf, 0xb6, 0xf2,
    0x10, 0x55, 0xf0, 0x39, 0x55, 0x0a, 0xe3, 0x9c, 0x0c, 0x63, 0xc2, 0x14,
    0x03, 0x94, 0x51, 0x0d, 0xb4, 0x22, 0x09, 0xf2, 0x5c, 0xb2, 0xd1, 0xc3,
    0xac, 0x6f, 0xa8, 0xc4, 0xac, 0xb8, 0xbc, 0x59, 0xe7, 0xed, 0x77, 0x6e,
    0xb1, 0x80, 0x58, 0x7d, 0xb2, 0x94, 0x46, 0xe5, 0x00, 0xe2, 0xb7, 0x33,
    0x48, 0x7a, 0xd3, 0x78, 0xe9, 0x26, 0x01, 0xc7, 0x00, 0x7b, 0x41, 0x6d,
    0x94, 0x3a, 0xe1, 0x50, 0x2b, 0x9f, 0x6b, 0x1c, 0x08, 0xa3, 0xfc, 0x0a,
    0x44, 0x81, 0x09, 0x41, 0x80, 0x23, 0x7b, 0xf6, 0x3f, 0xaf, 0x91, 0xa1,
    0x87, 0x75, 0x33, 0x15, 0xb8, 0xde, 0x32, 0x30, 0xb4, 0x5e, 0xfd};

struct expected_property
{
    const WCHAR *name;
    BYTE expected_data[64];
    DWORD expected_size;
    SECURITY_STATUS expected_status;
    BOOL todo;
    SECURITY_STATUS broken_status;
    BYTE broken_data[64];
};

static void check_property(int line, NCRYPT_KEY_HANDLE key, const struct expected_property *property)
{
    BYTE buffer[64] = {0};
    SECURITY_STATUS ret;
    unsigned int i;
    DWORD size;

    winetest_push_context("%s", wine_dbgstr_w(property->name));

    if (property->expected_status != ERROR_SUCCESS)
    {
        size = 0;
        ret = NCryptGetProperty(key, property->name, buffer, sizeof(buffer), &size, 0);
        todo_wine_if(property->todo)
        ok_(__FILE__, line)(ret == property->expected_status || broken(ret == property->broken_status),
                            "got unexpected return value %#lx\n", ret);
        if (ret == ERROR_SUCCESS)
        {
            ok_(__FILE__, line)(size == property->expected_size, "got unexpected size %lu\n", size);

            if (!wcscmp(property->name, NCRYPT_PROVIDER_HANDLE_PROPERTY))
                NCryptFreeObject((NCRYPT_HANDLE)buffer);
        }

        goto done;
    }

    size = 0;
    ret = NCryptGetProperty(key, property->name, NULL, 0, &size, 0);
    todo_wine_if(property->todo)
    ok_(__FILE__, line)(ret == property->expected_status || broken(ret == property->broken_status),
                        "got unexpected return value %#lx\n", ret);
    if (ret != ERROR_SUCCESS)
        goto done;
    ok_(__FILE__, line)(size == property->expected_size, "got unexpected size %lu\n", size);

    size = 0;
    ret = NCryptGetProperty(key, property->name, buffer, sizeof(buffer), &size, 0);
    ok_(__FILE__, line)(ret == property->expected_status, "got unexpected return value %#lx\n", ret);
    ok_(__FILE__, line)(size == property->expected_size, "got unexpected size %lu\n", size);
    if (ret == ERROR_SUCCESS && memcmp(property->expected_data, buffer, property->expected_size)
        && broken(memcmp(property->broken_data, buffer, property->expected_size)))
    {
        for (i = 0; i < size; i ++)
        {
            ok_(__FILE__, line)(0, "%#04x \n", buffer[i]);
        }
    }

done:
    winetest_pop_context();
}

#define check_properties(a, b) _check_properties(__LINE__, a, b)
static void _check_properties(int line, NCRYPT_PROV_HANDLE prov, NCRYPT_KEY_HANDLE key)
{
    struct expected_property properties[] =
    {
        /* NCrypt properties */
        {NCRYPT_NAME_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_UNIQUE_NAME_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_ALGORITHM_PROPERTY, {'R', 0, 'S', 0, 'A', 0}, sizeof(L"RSA"), ERROR_SUCCESS},
        {NCRYPT_LENGTH_PROPERTY, {0, 0x4} /* 1024 */, sizeof(DWORD)},
        {NCRYPT_LENGTHS_PROPERTY, {0, 0x2, 0, 0, 0, 0x40, 0, 0, 0x8, 0, 0, 0, 0, 0x4, 0, 0}, sizeof(DWORD) * 4 /* NCRYPT_SUPPORTED_LENGTHS */, ERROR_SUCCESS, FALSE, ERROR_SUCCESS, {0, 0x2, 0, 0, 0, 0x40, 0, 0, 0x40, 0, 0, 0, 0, 0x4, 0, 0}},
        {NCRYPT_BLOCK_LENGTH_PROPERTY, {0x80, 0, 0, 0}, sizeof(DWORD), ERROR_SUCCESS},
        {NCRYPT_UI_POLICY_PROPERTY, {0}, sizeof(NCRYPT_UI_POLICY), NTE_NOT_FOUND},
        {NCRYPT_EXPORT_POLICY_PROPERTY, {0}, sizeof(DWORD), ERROR_SUCCESS},
        {NCRYPT_WINDOW_HANDLE_PROPERTY, {0}, 0, NTE_NOT_FOUND},
        {NCRYPT_USE_CONTEXT_PROPERTY, {0}, 0, NTE_NOT_FOUND},
        {NCRYPT_IMPL_TYPE_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_KEY_USAGE_PROPERTY, {0xff, 0xff, 0xff, 0} /* NCRYPT_ALLOW_ALL_USAGES */, sizeof(DWORD), ERROR_SUCCESS},
        {NCRYPT_KEY_TYPE_PROPERTY, {0}, sizeof(DWORD), ERROR_SUCCESS},
        {NCRYPT_VERSION_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_SECURITY_DESCR_SUPPORT_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_SECURITY_DESCR_PROPERTY, {0}, 0, NTE_BAD_FLAGS},
        {NCRYPT_USE_COUNT_ENABLED_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_USE_COUNT_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_LAST_MODIFIED_PROPERTY, {0}, sizeof(FILETIME), NTE_NOT_FOUND},
        {NCRYPT_WINDOW_HANDLE_PROPERTY, {0}, 0, NTE_NOT_FOUND},
        {NCRYPT_MAX_NAME_LENGTH_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_ALGORITHM_GROUP_PROPERTY, {'R', 0, 'S', 0, 'A', 0}, sizeof(L"RSA")},
        {NCRYPT_PROVIDER_HANDLE_PROPERTY, {0}, sizeof(NCRYPT_PROV_HANDLE), ERROR_SUCCESS},
        {NCRYPT_PIN_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_READER_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_SMARTCARD_GUID_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_CERTIFICATE_PROPERTY, {0}, 0, NTE_NOT_FOUND, FALSE, NTE_NOT_SUPPORTED /* Win 7 */},
        {NCRYPT_PIN_PROMPT_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_USER_CERTSTORE_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_ROOT_CERTSTORE_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_SECURE_PIN_PROPERTY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_ASSOCIATED_ECDH_KEY, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_SCARD_PIN_ID, {0}, 0, NTE_NOT_SUPPORTED},
        {NCRYPT_SCARD_PIN_INFO, {0}, 0, NTE_NOT_SUPPORTED},
        /* BCrypt properties */
        {BCRYPT_ALGORITHM_NAME, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_AUTH_TAG_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_BLOCK_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_BLOCK_SIZE_LIST, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_CHAINING_MODE, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_EFFECTIVE_KEY_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_HASH_BLOCK_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_HASH_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_HASH_OID_LIST, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_KEY_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_KEY_LENGTHS, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_KEY_OBJECT_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_KEY_STRENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_OBJECT_LENGTH, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_PADDING_SCHEMES, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_PROVIDER_HANDLE, {0}, 0, NTE_NOT_SUPPORTED},
        {BCRYPT_SIGNATURE_LENGTH, {0x80, 0, 0, 0} /* 128 */, sizeof(DWORD), ERROR_SUCCESS, FALSE, NTE_NOT_SUPPORTED /* <= Win 8 */},
        {BCRYPT_PUBLIC_KEY_LENGTH, {0, 0x4} /* 1024 */, sizeof(DWORD), ERROR_SUCCESS, FALSE, NTE_NOT_SUPPORTED /* <= Win 8 */},
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(properties); i++)
    {
        if (!lstrcmpW(properties[i].name, NCRYPT_PROVIDER_HANDLE_PROPERTY))
            memcpy(properties[i].expected_data, &prov, sizeof(prov));

        check_property(line, key, &properties[i]);
    }
}

static void test_key_import_rsa(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    NCryptBuffer buf;
    NCryptBufferDesc desc;
    SECURITY_STATUS ret;

    prov = 0;
    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(prov, "got null handle\n");

    key = 0;
    ret = NCryptImportKey(prov, 0, BCRYPT_RSAPUBLIC_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(key, "got null handle\n");
    NCryptFreeObject(key);

    key = 0;
    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(key, "got null handle\n");
    NCryptFreeObject(key);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob), 49);
    ok(ret == NTE_BAD_FLAGS, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, invalid_rsa_key_blob,
                          sizeof(invalid_rsa_key_blob), 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, NULL, 0, 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);

    key = 0;
    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, rsa_key_blob_with_invalid_bit_length,
                          sizeof(rsa_key_blob_with_invalid_bit_length), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret); /* I'm not sure why, but this returns success */
    ok(key, "got null handle\n");
    NCryptFreeObject(key);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, rsa_key_blob_with_invalid_publicexp_size,
                          sizeof(rsa_key_blob_with_invalid_publicexp_size), 0);
    ok(ret == NTE_BAD_DATA, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob) - 1, 0);
    ok(ret == NTE_BAD_DATA, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob) + 1, 0);
    ok(ret == NTE_BAD_DATA, "got %#lx\n", ret);

    buf.cbBuffer   = sizeof(L"winetestkey");
    buf.BufferType = NCRYPTBUFFER_PKCS_KEY_NAME;
    buf.pvBuffer   = (void *)L"winetestkey";
    desc.ulVersion = NCRYPTBUFFER_VERSION;
    desc.cBuffers  = 1;
    desc.pBuffers  = &buf;
    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, &desc, &key, rsa_key_blob, sizeof(rsa_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    NCryptDeleteKey(key, 0);
    NCryptFreeObject(prov);
}

static void test_free_object(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;
    char *buf;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_RSAPUBLIC_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFreeObject(key);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    key = 0;
    ret = NCryptFreeObject(key);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    buf = calloc(1, 50);
    ret = NCryptFreeObject((NCRYPT_KEY_HANDLE)buf);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);
    free(buf);

    NCryptFreeObject(prov);
}

static void test_get_property(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;
    DWORD keylength, size;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptGetProperty(0, NCRYPT_LENGTH_PROPERTY, (BYTE *)&keylength, sizeof(keylength), &size, 0);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_RSAPUBLIC_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    check_properties(prov, key);
    NCryptFreeObject(key);

    ret = NCryptImportKey(prov, 0, BCRYPT_RSAPRIVATE_BLOB, NULL, &key, rsa_private_key_blob, sizeof(rsa_private_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    check_properties(prov, key);
    NCryptFreeObject(key);

    ret = NCryptImportKey(prov, 0, BCRYPT_RSAFULLPRIVATE_BLOB, NULL, &key, rsa_full_private_key_blob, sizeof(rsa_full_private_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    check_properties(prov, key);
    NCryptFreeObject(key);

    NCryptFreeObject(prov);
}

static void test_set_property(void)
{
    NCRYPT_PROV_HANDLE prov;
    SECURITY_STATUS ret;
    NCRYPT_KEY_HANDLE key;
    DWORD keylength;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_RSAPUBLIC_BLOB, NULL, &key, rsa_key_blob, sizeof(rsa_key_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    keylength = 2048;
    ret = NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, (BYTE *)&keylength, sizeof(keylength), 0);
    ok(ret == ERROR_SUCCESS || broken(ret == NTE_INVALID_HANDLE), "got %#lx\n", ret);

    ret = NCryptSetProperty(0, NCRYPT_LENGTH_PROPERTY, (BYTE *)&keylength, sizeof(keylength), 0);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    ret = NCryptSetProperty(key, NCRYPT_NAME_PROPERTY, (BYTE *)L"Key name", sizeof(L"Key name"), 0);
    ok(ret == NTE_NOT_SUPPORTED, "got %#lx\n", ret);
    NCryptFreeObject(key);

    key = 0;
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(key, "got null handle\n");

    keylength = 2048;
    ret = NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, (BYTE *)&keylength, sizeof(keylength), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptSetProperty(key, NCRYPT_PROVIDER_HANDLE_PROPERTY, (BYTE *)&prov, sizeof(prov), 0);
    ok(ret == NTE_NOT_SUPPORTED, "got %#lx\n", ret);

    ret = NCryptSetProperty(key, NCRYPT_NAME_PROPERTY, (BYTE *)L"Key name", sizeof(L"Key name"), 0);
    ok(ret == NTE_NOT_SUPPORTED, "got %#lx\n", ret);

    ret = NCryptSetProperty(key, L"My Custom Property", (BYTE *)L"value", sizeof(L"value"), 0);
    ok(ret == NTE_NOT_SUPPORTED, "got %#lx\n", ret);
    NCryptDeleteKey(key, 0);
    NCryptFreeObject(prov);
}

static void test_create_persisted_key(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    key = 0;
    ret = NCryptCreatePersistedKey(0, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    ret = NCryptCreatePersistedKey(prov, &key, NULL, NULL, 0, 0);
    ok(ret == HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER) || broken(ret == NTE_FAIL), "got %#lx\n", ret);

    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(key, "got null handle\n");

    check_properties(prov, key);

    NCryptFinalizeKey(key, 0);
    NCryptDeleteKey(key, 0);

    key = 0;
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS || broken(ret == NTE_NOT_SUPPORTED) /* win 7 */, "got %#lx\n", ret);
    if (ret == NTE_NOT_SUPPORTED) win_skip("broken, symmetric keys not supported.\n");
    else
    {
        ok(key, "got null handle\n");
        NCryptDeleteKey(key, 0);
    }
    NCryptFreeObject(prov);
}

static void test_finalize_key(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptFinalizeKey(key, 0);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    ret = NCryptFinalizeKey(0, 0);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    NCryptDeleteKey(key, 0);
}

static UCHAR signature_pubkey_blob[] = {
  0x52, 0x53, 0x41, 0x31, 0x00, 0x08, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
  0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x01, 0x00, 0x01, 0xb4, 0xdb, 0x15, 0x24, 0xd0, 0x9a, 0xf4, 0xa3, 0x22,
  0x04, 0xbe, 0xbd, 0xda, 0xb4, 0x3b, 0x1f, 0x9d, 0x5f, 0x2a, 0x3e, 0xe7,
  0x42, 0xd7, 0xfa, 0xbc, 0xeb, 0x4e, 0xba, 0xcf, 0x92, 0x5d, 0x42, 0x0e,
  0xc0, 0xb0, 0x0f, 0xcc, 0xc3, 0x03, 0x69, 0x23, 0xb9, 0xc2, 0x07, 0xf7,
  0xf5, 0x19, 0xef, 0x9f, 0xb6, 0xd4, 0x6d, 0x35, 0x0d, 0x4c, 0x3a, 0x2b,
  0x37, 0x9d, 0x4d, 0x61, 0xce, 0x30, 0x33, 0x27, 0xe4, 0x9a, 0xca, 0x23,
  0xd6, 0x8f, 0x90, 0x33, 0xba, 0x5b, 0x16, 0xab, 0xa6, 0xda, 0x7a, 0x16,
  0x8e, 0xae, 0xf9, 0x6f, 0x29, 0xe2, 0xf1, 0x3d, 0xf0, 0xb6, 0xb4, 0x70,
  0xc0, 0x6d, 0xfc, 0x73, 0xf1, 0x3e, 0xdf, 0x02, 0x2c, 0xab, 0x24, 0x7a,
  0xd8, 0x8b, 0xcf, 0x63, 0xd0, 0x1a, 0x76, 0xb3, 0x11, 0x22, 0x5d, 0xf6,
  0x72, 0xb5, 0xd1, 0x6b, 0x83, 0xcd, 0x63, 0x5d, 0x3d, 0x03, 0xa2, 0xe0,
  0x36, 0xe8, 0x54, 0xe9, 0x6f, 0x04, 0xb3, 0x1a, 0xdf, 0x35, 0xd7, 0x01,
  0x57, 0xc7, 0x8d, 0x81, 0x4b, 0x39, 0x0c, 0x92, 0x71, 0x0b, 0x7d, 0x05,
  0xb4, 0xa4, 0xb4, 0xd4, 0x73, 0x55, 0x85, 0x19, 0xd5, 0x37, 0x7f, 0xcd,
  0x81, 0xd3, 0xf2, 0x62, 0x60, 0xfb, 0x6a, 0x1a, 0xda, 0xb4, 0x83, 0xfa,
  0x87, 0xac, 0x51, 0x3a, 0xb4, 0xc2, 0x03, 0xd3, 0xc6, 0xf0, 0x20, 0xca,
  0x10, 0xfd, 0xeb, 0xd8, 0x85, 0xb9, 0x74, 0x29, 0x83, 0xda, 0xa2, 0xee,
  0xcc, 0xf4, 0xf6, 0x18, 0xbc, 0x84, 0x92, 0xf5, 0xdb, 0x71, 0x14, 0xb9,
  0x62, 0x54, 0x4b, 0x64, 0x58, 0x95, 0xbc, 0x69, 0xc1, 0xcd, 0xac, 0x4b,
  0x7c, 0x1d, 0xc4, 0xe7, 0x6c, 0x44, 0x80, 0x5e, 0x88, 0x3a, 0x9c, 0xbd,
  0xd5, 0xa5, 0x2f, 0xa6, 0x73, 0x65, 0x48, 0x00, 0x5e, 0xfd, 0xe9, 0x4e,
  0xd7, 0x6c, 0x59, 0x47, 0x9b, 0xd1, 0x9d};

static UCHAR signature_pkcs1_sha256[] = {
  0xad, 0x3d, 0x2f, 0x31, 0x87, 0xba, 0x5b, 0xdc, 0x84, 0x95, 0x77, 0x68,
  0xf9, 0x9c, 0xd2, 0x38, 0x5b, 0x9f, 0x09, 0xc3, 0x8e, 0x9e, 0x8e, 0x8d,
  0x49, 0x56, 0x31, 0x09, 0x55, 0xc6, 0xd2, 0x1a, 0xb3, 0x00, 0x71, 0x60,
  0x84, 0x38, 0xf7, 0x1b, 0xc0, 0x43, 0x87, 0x31, 0x2d, 0xcc, 0xf2, 0x49,
  0x5f, 0x21, 0x8e, 0x77, 0x16, 0x57, 0xd7, 0xe9, 0x37, 0x3a, 0xe9, 0x91,
  0x5b, 0xc5, 0xea, 0x34, 0xb5, 0xf7, 0x4d, 0xaa, 0x65, 0x06, 0xef, 0xc6,
  0x14, 0xfa, 0xa7, 0x1e, 0xe5, 0xc6, 0x18, 0xfe, 0x06, 0x64, 0xe7, 0x6e,
  0x11, 0x83, 0x03, 0x4c, 0x91, 0x47, 0x60, 0x88, 0x12, 0x0c, 0x5e, 0xcc,
  0x3a, 0x93, 0x2f, 0x5c, 0x57, 0x5b, 0x66, 0x55, 0xa3, 0xe5, 0xf4, 0x3c,
  0x6f, 0xe9, 0xd8, 0xfd, 0xcc, 0x19, 0xc8, 0xf8, 0x13, 0x21, 0x3d, 0x29,
  0xee, 0x3c, 0xb2, 0xb4, 0x3f, 0x36, 0xd8, 0x82, 0xb1, 0xa9, 0x34, 0x89,
  0x2a, 0x7a, 0x42, 0x4a, 0x13, 0x0a, 0x0b, 0x50, 0xbe, 0x43, 0xa8, 0x2c,
  0x5a, 0x86, 0x65, 0x9f, 0xab, 0x86, 0x25, 0x44, 0xbb, 0x6b, 0xca, 0x04,
  0xca, 0xa5, 0xe7, 0x8e, 0xe2, 0x1d, 0xa8, 0x31, 0x90, 0x85, 0x6a, 0xd9,
  0xaf, 0x67, 0x8c, 0x1a, 0x13, 0xea, 0xa8, 0xfd, 0x3d, 0xc0, 0xb0, 0x3f,
  0xde, 0x6a, 0xc9, 0x65, 0xeb, 0x0a, 0xa6, 0x9b, 0xfc, 0x97, 0x0a, 0x72,
  0xaf, 0x04, 0xde, 0x3f, 0xcb, 0xac, 0x97, 0x6e, 0xfa, 0xbb, 0xd8, 0x6e,
  0xad, 0x0d, 0x10, 0xc6, 0x34, 0x18, 0x50, 0xb9, 0x12, 0xd4, 0x6b, 0xd5,
  0x3d, 0x9d, 0xfb, 0x31, 0x8d, 0x96, 0x39, 0x4d, 0x20, 0x91, 0x40, 0x06,
  0xca, 0xe6, 0x33, 0x73, 0x76, 0x2a, 0xe3, 0xab, 0xaf, 0x9d, 0xe9, 0x4e,
  0xb7, 0xe0, 0x4b, 0x45, 0x23, 0x07, 0xe9, 0xe2, 0xab, 0xdc, 0x9f, 0x5a,
  0xed, 0xbe, 0x76, 0x27};

static UCHAR invalid_signature[] = {
  0x4f, 0x8f, 0x88, 0x43, 0xed, 0x9e, 0xe8, 0x75, 0x0f, 0xe7, 0x32, 0xab,
  0x07, 0xcc, 0x6c, 0x8d, 0x56, 0xaa, 0x78, 0xf8, 0x43, 0x62, 0x4c, 0x0c,
  0xd5, 0x45, 0x2c, 0x3d, 0x28, 0x6f, 0xbc, 0x8b, 0xc1, 0x9f, 0xfe, 0x33,
  0x50, 0x4e, 0xd0, 0x6a, 0x83, 0xf8, 0x0e, 0xc8, 0x19, 0x59, 0xde, 0x25,
  0xf0, 0x7b, 0x4e, 0x3d, 0x9d, 0xc7, 0xbf, 0x72, 0xc3, 0x26, 0x48, 0xb6,
  0x19, 0x08, 0x3f, 0x05, 0xe8, 0x76, 0x2c, 0x11, 0x49, 0xfb, 0xa1, 0xc0,
  0xae, 0x6e, 0x30, 0xf8, 0x10, 0x61, 0x9f, 0x53, 0xc6, 0xeb, 0x7c, 0x7c,
  0x94, 0x5f, 0xca, 0xe5, 0x41, 0x40, 0xd6, 0x83, 0xa8, 0x4a, 0x45, 0x5c,
  0x77, 0x69, 0xf2, 0x89, 0xe9, 0xf7, 0x81, 0xa1, 0xae, 0x77, 0xf5, 0xec,
  0x41, 0x4b, 0xfc, 0x82, 0x7f, 0xee, 0x4e, 0x5b, 0x43, 0xdd, 0xcc, 0xe8,
  0x90, 0x12, 0xf0, 0x9a, 0xd0, 0xbc, 0x56, 0xd8, 0xeb, 0xd6, 0xfc, 0x80,
  0x48, 0x26, 0x8c, 0x63, 0x5c, 0x55, 0xd9, 0x6c, 0xb5, 0x10, 0xc1, 0xab,
  0x98, 0x3c, 0xe1, 0x25, 0x13, 0x4e, 0xc2, 0xdc, 0xd5, 0x4a, 0x25, 0xe5,
  0xc7, 0x9f, 0xfc, 0xf8, 0x53, 0x53, 0x12, 0x4c, 0xc1, 0x6c, 0x67, 0xa9,
  0x9e, 0x6e, 0x88, 0x2e, 0x93, 0xa3, 0x3f, 0x2d, 0xd3, 0xc5, 0xf4, 0x25,
  0xe2, 0x0f, 0x8f, 0xc0, 0x2b, 0x30, 0x94, 0x9d, 0xc0, 0x09, 0x31, 0x6c,
  0x19, 0xf7, 0x2e, 0x72, 0x6b, 0xb3, 0xf6, 0x78, 0x91, 0xca, 0x95, 0x28,
  0x9f, 0xf6, 0xd0, 0x77, 0x1c, 0x73, 0xff, 0x30, 0xe7, 0x02, 0xc3, 0xc8,
  0x0e, 0x95, 0x4f, 0x02, 0x96, 0xc5, 0xa9, 0x02, 0xb8, 0xaa, 0x97, 0xac,
  0x37, 0x47, 0xa9, 0x6d, 0xcb, 0x25, 0xb3, 0x8d, 0x20, 0xc5, 0xb6, 0x49,
  0xd8, 0xaf, 0x1a, 0xad, 0x62, 0x8c, 0x79, 0x60, 0x73, 0x8d, 0x46, 0x1e,
  0xe5, 0x23, 0x39, 0x44};

static UCHAR sha256_hash[] = {
  0x27, 0x51, 0x8b, 0xa9, 0x68, 0x30, 0x11, 0xf6, 0xb3, 0x96, 0x07, 0x2c,
  0x05, 0xf6, 0x65, 0x6d, 0x04, 0xf5, 0xfb, 0xc3, 0x78, 0x7c, 0xf9, 0x24,
  0x90, 0xec, 0x60, 0x6e, 0x50, 0x92, 0xe3, 0x26};

static void test_verify_signature(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    BCRYPT_PKCS1_PADDING_INFO padinfo, invalid_padinfo;
    SECURITY_STATUS ret;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, signature_pubkey_blob,
                          sizeof(signature_pubkey_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    padinfo.pszAlgId = BCRYPT_SHA256_ALGORITHM;
    ret = NCryptVerifySignature(key, &padinfo, sha256_hash, sizeof(sha256_hash), signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptVerifySignature(key, &padinfo, sha256_hash, sizeof(sha256_hash), invalid_signature,
                                sizeof(invalid_signature), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_BAD_SIGNATURE, "got %#lx\n", ret);

    ret = NCryptVerifySignature(key, NULL, sha256_hash, sizeof(sha256_hash), signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);

    ret = NCryptVerifySignature(0, &padinfo, sha256_hash, sizeof(sha256_hash), signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);

    ret = NCryptVerifySignature(key, &padinfo, NULL, sizeof(sha256_hash), signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER) || broken(ret == NTE_FAIL) /* win7 */, "got %#lx\n", ret);

    ret = NCryptVerifySignature(key, &padinfo, sha256_hash, 4, signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);

    ret = NCryptVerifySignature(key, &padinfo, sha256_hash, sizeof(sha256_hash), NULL,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER) || broken(ret == NTE_FAIL) /* win7 */, "got %#lx\n", ret);

    ret = NCryptVerifySignature(key, &padinfo, sha256_hash, sizeof(sha256_hash), signature_pkcs1_sha256, 4,
                                NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);

    invalid_padinfo.pszAlgId = BCRYPT_MD5_ALGORITHM;
    ret = NCryptVerifySignature(key, &invalid_padinfo, sha256_hash, sizeof(sha256_hash), signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);

    NCryptFreeObject(key);
    NCryptFreeObject(prov);
}

static void test_NCryptIsAlgSupported(void)
{
    NCRYPT_PROV_HANDLE prov;
    SECURITY_STATUS ret;

    NCryptOpenStorageProvider(&prov, NULL, 0);
    ret = NCryptIsAlgSupported(0, BCRYPT_RSA_ALGORITHM, 0);
    ok(ret == NTE_INVALID_HANDLE, "expected NTE_INVALID_HANDLE, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, NULL, 0);
    ok(ret == HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER) || broken(ret == NTE_FAIL) /* win7 */, "got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_RSA_ALGORITHM, 20);
    ok(ret == NTE_BAD_FLAGS, "expected NTE_BAD_FLAGS, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_RSA_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS, "expected BCRYPT_RSA_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_RSA_ALGORITHM, NCRYPT_SILENT_FLAG);
    ok(ret == ERROR_SUCCESS, "expected BCRYPT_RSA_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_3DES_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS || broken(ret == NTE_NOT_SUPPORTED) /* win7 */,
       "expected BCRYPT_3DES_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_AES_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS || broken(ret == NTE_NOT_SUPPORTED) /* win7 */,
       "expected BCRYPT_AES_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_ECDH_P256_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS, "expected BCRYPT_ECDH_P256_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_ECDSA_P256_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS, "expected BCRYPT_ECDSA_P256_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_ECDSA_P384_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS, "expected BCRYPT_ECDSA_P384_ALGORITHM to be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_DSA_ALGORITHM, 0);
    ok(ret == ERROR_SUCCESS, "expected BCRYPT_DSA_ALGORITHM to be supported, got %#lx\n", ret);

    /* Not supported */
    ret = NCryptIsAlgSupported(prov, BCRYPT_SHA256_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_SHA256_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_SHA384_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_SHA384_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_SHA512_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_SHA512_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_SHA1_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_SHA1_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_MD5_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_MD5_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_MD4_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_MD4_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_MD2_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_MD2_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_RSA_SIGN_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_RSA_SIGN_ALGORITHM to not be supported, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_RSA_SIGN_ALGORITHM, 20);
    ok(ret == NTE_BAD_FLAGS, "expected NTE_BAD_FLAGS, got %#lx\n", ret);

    ret = NCryptIsAlgSupported(prov, BCRYPT_RNG_ALGORITHM, 0);
    ok(ret == NTE_NOT_SUPPORTED, "expected BCRYPT_RNG_ALGORITHM to not be supported, got %#lx\n", ret);
    NCryptFreeObject(prov);
}

static UCHAR data_to_encrypt[12] = "Hello world";

static void test_NCryptEncrypt(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;
    BYTE *output_a;
    BYTE *output_b;
    DWORD output_size;

    NCryptOpenStorageProvider(&prov, NULL, 0);
    NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);

    /* Test encrypt with invalid key handle */
    ret = NCryptEncrypt(prov, data_to_encrypt, sizeof(data_to_encrypt), NULL, NULL, 0,
                        &output_size, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_HANDLE, "got %lx\n", ret);

    /* Test encrypt with a non finalized key */
    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, NULL, 0,
                        &output_size, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_BAD_KEY_STATE, "got %lx\n", ret);

    NCryptFinalizeKey(key, 0);

    /* Test encrypt with invalid flags */
    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, NULL, 0,
                        &output_size, 51342);
    ok(ret == NTE_BAD_FLAGS, "got %lx\n", ret);

    /* Test no padding with RSA */
    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, NULL, 0, &output_size,
                        NCRYPT_NO_PADDING_FLAG);
    ok(ret == ERROR_SUCCESS, "got %lx\n", ret);
    ok(output_size == 128, "got %ld\n", output_size);

    output_a = malloc(output_size);
    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, output_a, output_size,
                        &output_size, NCRYPT_NO_PADDING_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "got %lx\n", ret);
    free(output_a);

    /* Test output RSA with PKCS1. PKCS1 should append a random padding to the data, so the output should be different
     * with each call. */
    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, NULL, 0,
                        &output_size, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == ERROR_SUCCESS, "got %lx\n", ret);
    ok(output_size == 128, "got %ld\n", output_size);

    output_a = malloc(output_size);
    output_b = malloc(output_size);

    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, output_a, 12,
                        &output_size, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_BUFFER_TOO_SMALL, "got %lx\n", ret);

    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, output_a, output_size,
                        &output_size, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == ERROR_SUCCESS, "got %lx\n", ret);

    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, output_b, output_size,
                        &output_size, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == ERROR_SUCCESS, "got %lx\n", ret);
    ok(memcmp(output_a, output_b, 128), "expected to have different outputs.\n");

    free(output_a);
    free(output_b);
    NCryptDeleteKey(key, 0);
    NCryptFreeObject(prov);
}

static void test_NCryptDecrypt(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;
    BYTE encrypted[128], unencrypted[128];
    DWORD size;

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(!ret, "got %lx\n", ret);
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(!ret, "got %lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(!ret, "got %lx\n", ret);

    size = sizeof(encrypted);
    memset(encrypted, 0, sizeof(encrypted));
    ret = NCryptEncrypt(key, data_to_encrypt, sizeof(data_to_encrypt), NULL, encrypted, size, &size,
                        NCRYPT_PAD_PKCS1_FLAG);
    ok(!ret, "got %lx\n", ret);

    size = sizeof(unencrypted);
    memset(unencrypted, 0, sizeof(unencrypted));
    ret = NCryptDecrypt(key, encrypted, sizeof(encrypted), NULL, unencrypted, size, &size, NCRYPT_PAD_PKCS1_FLAG);
    ok(!ret, "got %lx\n", ret);
    ok(!memcmp(unencrypted, data_to_encrypt, sizeof(data_to_encrypt)), "wrong data\n");

    NCryptDeleteKey(key, 0);
    NCryptFreeObject(prov);
}

static void test_NCryptExportKey(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;
    DWORD size, policy;
    BYTE buffer[1024];

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    policy = NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG;
    ret = NCryptSetProperty(key, NCRYPT_EXPORT_POLICY_PROPERTY, (BYTE *)&policy, sizeof(policy), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    NCryptFinalizeKey(key, 0);

    size = 0;
    ret = NCryptExportKey(key, 0, BCRYPT_RSAPRIVATE_BLOB, NULL, buffer, sizeof(buffer), &size, 0);
    ok(ret == ERROR_SUCCESS, "got unexpected return value %lx\n", ret);
    ok(size == 283, "got %lu\n", size);

    size = 0;
    ret = NCryptExportKey(key, 0, BCRYPT_RSAFULLPRIVATE_BLOB, NULL, buffer, sizeof(buffer), &size, 0);
    ok(ret == ERROR_SUCCESS, "got unexpected return value %lx\n", ret);
    ok(size == 603, "got %lu\n", size);

    NCryptDeleteKey(key, 0);
    NCryptFreeObject(prov);
}

static void test_NCryptImportKey(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key, key2;
    SECURITY_STATUS ret;
    DWORD size;
    BYTE buffer[256];

    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(!ret, "got %#lx\n", ret);
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0, 0);
    ok(!ret, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(!ret, "got %#lx\n", ret);

    size = 0;
    ret = NCryptExportKey(key, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, buffer, sizeof(buffer), &size, 0);
    ok(!ret, "got %#lx\n", ret);
    ok(size == 72, "got %lu\n", size);

    ret = NCryptImportKey(prov, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, &key2, buffer, size, 0);
    ok(!ret, "got %#lx\n", ret);

    size = 0;
    memset(buffer, 0, sizeof(buffer));
    ret = NCryptGetProperty(key2, NCRYPT_ALGORITHM_GROUP_PROPERTY, buffer, sizeof(buffer), &size, 0);
    ok(!ret, "got %#lx\n", ret);
    ok(!wcscmp((const WCHAR *)buffer, L"ECDSA"), "got %s\n", wine_dbgstr_w((const WCHAR *)buffer));

    NCryptDeleteKey(key, 0);
    NCryptDeleteKey(key2, 0);
    NCryptFreeObject(prov);
}

static void test_provider_and_custom_properties(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    SECURITY_STATUS ret;
    DWORD dw = 0, size = 0;
    WCHAR wstr[256];
    BYTE buf[64];

    /* NC-01: Provider properties + NCRYPT_PERSIST_ONLY_FLAG custom properties + NCryptIsKeyHandle */
    ret = NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(!NCryptIsKeyHandle(prov), "provider should not be a key handle\n");
    ok(!NCryptIsKeyHandle(0), "NULL should not be a key handle\n");

    ret = NCryptGetProperty(prov, NCRYPT_IMPL_TYPE_PROPERTY, (BYTE *)&dw, sizeof(dw), &size, 0);
    ok(ret == ERROR_SUCCESS && size == 4 && (dw & NCRYPT_IMPL_SOFTWARE_FLAG), "Impl Type got %#lx, %#lx\n", ret, dw);

    dw = 0;
    ret = NCryptGetProperty(prov, NCRYPT_MAX_NAME_LENGTH_PROPERTY, (BYTE *)&dw, sizeof(dw), &size, 0);
    ok(ret == ERROR_SUCCESS && dw == MAX_PATH, "Max Name Length got %#lx, %lu\n", ret, dw);

    dw = 0;
    ret = NCryptGetProperty(prov, NCRYPT_VERSION_PROPERTY, (BYTE *)&dw, sizeof(dw), &size, 0);
    ok(ret == ERROR_SUCCESS && dw == 0x00010000, "Version got %#lx, %#lx\n", ret, dw);

    dw = 0;
    ret = NCryptGetProperty(prov, NCRYPT_SECURITY_DESCR_SUPPORT_PROPERTY, (BYTE *)&dw, sizeof(dw), &size, 0);
    ok(ret == ERROR_SUCCESS && dw == 1, "SecDescrSupport got %#lx, %lu\n", ret, dw);

    memset(wstr, 0, sizeof(wstr));
    ret = NCryptGetProperty(prov, NCRYPT_NAME_PROPERTY, (BYTE *)wstr, sizeof(wstr), &size, 0);
    ok(ret == ERROR_SUCCESS && !wcscmp(wstr, MS_KEY_STORAGE_PROVIDER), "Name got %#lx\n", ret);

    ret = NCryptGetProperty(prov, NCRYPT_USE_CONTEXT_PROPERTY, (BYTE *)wstr, sizeof(wstr), &size, 0);
    ok(ret == NTE_NOT_FOUND, "unset UseContext got %#lx\n", ret);
    ret = NCryptSetProperty(prov, NCRYPT_USE_CONTEXT_PROPERTY, (BYTE *)L"TestCtx", sizeof(L"TestCtx"), 0);
    ok(ret == ERROR_SUCCESS, "set UseContext got %#lx\n", ret);
    ret = NCryptGetProperty(prov, NCRYPT_USE_CONTEXT_PROPERTY, (BYTE *)wstr, sizeof(wstr), &size, 0);
    ok(ret == ERROR_SUCCESS && !wcscmp(wstr, L"TestCtx"), "get UseContext got %#lx\n", ret);

    ret = NCryptGetProperty(prov, L"UnknownProp", buf, sizeof(buf), &size, 0);
    ok(ret == NTE_NOT_SUPPORTED, "unknown prov prop got %#lx\n", ret);

    /* Custom properties with NCRYPT_PERSIST_ONLY_FLAG on a key */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ok(NCryptIsKeyHandle(key), "key should be a key handle\n");

    ret = NCryptGetProperty(key, L"My Custom Property", buf, sizeof(buf), &size, NCRYPT_PERSIST_ONLY_FLAG);
    ok(ret == NTE_NOT_FOUND, "missing custom prop got %#lx\n", ret);

    ret = NCryptSetProperty(key, L"My Custom Property", (BYTE *)"hello-custom", 12, NCRYPT_PERSIST_ONLY_FLAG);
    ok(ret == ERROR_SUCCESS, "set custom prop got %#lx\n", ret);

    size = 0;
    ret = NCryptGetProperty(key, L"My Custom Property", NULL, 0, &size, NCRYPT_PERSIST_ONLY_FLAG);
    ok(ret == ERROR_SUCCESS && size == 12, "query custom prop size got %#lx, %lu\n", ret, size);

    memset(buf, 0, sizeof(buf));
    ret = NCryptGetProperty(key, L"My Custom Property", buf, 5, &size, NCRYPT_PERSIST_ONLY_FLAG);
    ok(ret == NTE_BUFFER_TOO_SMALL && size == 12, "small custom prop got %#lx, %lu\n", ret, size);

    ret = NCryptGetProperty(key, L"My Custom Property", buf, sizeof(buf), &size, NCRYPT_PERSIST_ONLY_FLAG);
    ok(ret == ERROR_SUCCESS && size == 12 && !memcmp(buf, "hello-custom", 12), "get custom prop got %#lx\n", ret);

    /* Without NCRYPT_PERSIST_ONLY_FLAG, custom prop is NOT returned */
    ret = NCryptGetProperty(key, L"My Custom Property", buf, sizeof(buf), &size, 0);
    ok(ret == NTE_NOT_SUPPORTED, "custom prop without flag got %#lx\n", ret);

    /* 65-char custom property name rejected */
    ret = NCryptSetProperty(key, L"01234567890123456789012345678901234567890123456789012345678901234",
                            (BYTE *)"x", 1, NCRYPT_PERSIST_ONLY_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "65-char custom prop got %#lx\n", ret);

    /* Security Descr with dwFlags=0 -> NTE_BAD_FLAGS */
    ret = NCryptGetProperty(key, NCRYPT_SECURITY_DESCR_PROPERTY, buf, sizeof(buf), &size, 0);
    ok(ret == NTE_BAD_FLAGS, "SecDescr flags=0 got %#lx\n", ret);

    NCryptDeleteKey(key, 0);
    NCryptFreeObject(prov);
}

static void test_symmetric_and_persisted_keys(void)
{
    static const WCHAR * const sym_kdf_algs[] =
    {
        BCRYPT_AES_ALGORITHM, BCRYPT_3DES_ALGORITHM, BCRYPT_DES_ALGORITHM,
        BCRYPT_RC2_ALGORITHM, BCRYPT_SP800108_CTR_HMAC_ALGORITHM, BCRYPT_PBKDF2_ALGORITHM,
    };
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key, key2;
    SECURITY_STATUS ret;
    DWORD i, bitlen, policy, size;
    BYTE iv[16], plain[23] = "AES-CBC via NCrypt API!", ct[64], pt[64];
    WCHAR namebuf[128];

    /* NC-02 & NC-03: Symmetric/KDF creation, persisted keys, unfinalized encrypt/decrypt, AES round-trip */
    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* Bad flags, bad legacy key spec, invalid name prefix */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, NULL, 0, 0x01);
    ok(ret == NTE_BAD_FLAGS, "bad flags got %#lx\n", ret);
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, L"\\\\~\\bad", 0, 0);
    ok(ret == NTE_INVALID_PARAMETER, "bad prefix got %#lx\n", ret);
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, NULL, 99, 0);
    ok(ret == NTE_INVALID_PARAMETER, "bad keyspec got %#lx\n", ret);

    for (i = 0; i < ARRAY_SIZE(sym_kdf_algs); i++)
    {
        key = 0;
        ret = NCryptCreatePersistedKey(prov, &key, sym_kdf_algs[i], NULL, 0, 0);
        ok(ret == ERROR_SUCCESS && key != 0, "%s: create got %#lx\n", wine_dbgstr_w(sym_kdf_algs[i]), ret);
        ret = NCryptFinalizeKey(key, 0);
        ok(ret == ERROR_SUCCESS, "%s: finalize got %#lx\n", wine_dbgstr_w(sym_kdf_algs[i]), ret);
        NCryptDeleteKey(key, 0);
    }

    /* Persisted AES key + unfinalized check (NC-03) + encrypt/decrypt round-trip + OpenKey/NTE_EXISTS */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, L"WineTestPersistedAES", 0,
                                   NCRYPT_OVERWRITE_KEY_FLAG);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* NC-03: unfinalized AES key Encrypt/Decrypt -> NTE_BAD_KEY_STATE even with NULL/0 */
    ret = NCryptEncrypt(key, NULL, 0, NULL, NULL, 0, NULL, 0);
    ok(ret == NTE_BAD_KEY_STATE, "unfinalized AES encrypt got %#lx\n", ret);
    ret = NCryptDecrypt(key, NULL, 0, NULL, NULL, 0, NULL, 0);
    ok(ret == NTE_BAD_KEY_STATE, "unfinalized AES decrypt got %#lx\n", ret);

    bitlen = 128;
    ret = NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, (BYTE *)&bitlen, sizeof(bitlen), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, BCRYPT_CHAINING_MODE, (BYTE *)BCRYPT_CHAIN_MODE_CBC, sizeof(BCRYPT_CHAIN_MODE_CBC), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    policy = NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG;
    ret = NCryptSetProperty(key, NCRYPT_EXPORT_POLICY_PROPERTY, (BYTE *)&policy, sizeof(policy), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* Persisted key Name, Unique Name, Modified */
    memset(namebuf, 0, sizeof(namebuf));
    ret = NCryptGetProperty(key, NCRYPT_NAME_PROPERTY, (BYTE *)namebuf, sizeof(namebuf), &size, 0);
    ok(ret == ERROR_SUCCESS && !wcscmp(namebuf, L"WineTestPersistedAES"), "Name got %#lx\n", ret);
    ret = NCryptGetProperty(key, NCRYPT_UNIQUE_NAME_PROPERTY, (BYTE *)namebuf, sizeof(namebuf), &size, 0);
    ok(ret == ERROR_SUCCESS && size > sizeof(WCHAR), "UniqueName got %#lx\n", ret);
    {
        FILETIME ft;
        ret = NCryptGetProperty(key, NCRYPT_LAST_MODIFIED_PROPERTY, (BYTE *)&ft, sizeof(ft), &size, 0);
        ok(ret == ERROR_SUCCESS && size == sizeof(ft), "Modified got %#lx\n", ret);
    }

    /* Duplicate name without OVERWRITE -> NTE_EXISTS */
    ret = NCryptCreatePersistedKey(prov, &key2, BCRYPT_AES_ALGORITHM, L"WineTestPersistedAES", 0, 0);
    ok(ret == NTE_EXISTS, "duplicate persisted key got %#lx\n", ret);

    /* AES-128-CBC encrypt with key, then reopen with NCryptOpenKey and decrypt! */
    memset(iv, 0x5a, sizeof(iv));
    ret = NCryptSetProperty(key, BCRYPT_INITIALIZATION_VECTOR, iv, sizeof(iv), 0);
    ok(ret == ERROR_SUCCESS, "set IV got %#lx\n", ret);

    size = 0;
    ret = NCryptEncrypt(key, plain, sizeof(plain), NULL, ct, sizeof(ct), &size, BCRYPT_BLOCK_PADDING);
    ok(ret == ERROR_SUCCESS && size == 32, "AES encrypt got %#lx, %lu\n", ret, size);

    ret = NCryptOpenKey(prov, &key2, L"WineTestPersistedAES", 0, 0);
    ok(ret == ERROR_SUCCESS, "OpenKey got %#lx\n", ret);
    ret = NCryptSetProperty(key2, BCRYPT_INITIALIZATION_VECTOR, iv, sizeof(iv), 0);
    ok(ret == ERROR_SUCCESS, "set IV2 got %#lx\n", ret);
    memset(pt, 0, sizeof(pt));
    ret = NCryptDecrypt(key2, ct, 32, NULL, pt, sizeof(pt), &size, BCRYPT_BLOCK_PADDING);
    ok(ret == ERROR_SUCCESS && size == sizeof(plain) && !memcmp(pt, plain, sizeof(plain)),
       "AES decrypt via reopened key got %#lx, %lu\n", ret, size);

    /* Enumerate persisted keys and find WineTestPersistedAES */
    {
        void *enum_state = NULL;
        NCryptKeyName *kname = NULL;
        BOOL found_persisted = FALSE;
        while ((ret = NCryptEnumKeys(prov, NULL, &kname, &enum_state, 0)) == ERROR_SUCCESS)
        {
            if (!wcscmp(kname->pszName, L"WineTestPersistedAES")) found_persisted = TRUE;
            NCryptFreeBuffer(kname);
        }
        ok(ret == NTE_NO_MORE_ITEMS, "EnumKeys end got %#lx\n", ret);
        ok(found_persisted, "persisted key not found by NCryptEnumKeys\n");
        if (enum_state) NCryptFreeBuffer(enum_state);
    }

    NCryptFreeObject(key2);
    NCryptDeleteKey(key, 0);
    ret = NCryptOpenKey(prov, &key2, L"WineTestPersistedAES", 0, 0);
    ok(ret == NTE_BAD_KEYSET, "deleted key OpenKey got %#lx\n", ret);

    NCryptFreeObject(prov);
}

static void test_rsa_pkcs1_verify_extended(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    BCRYPT_PKCS1_PADDING_INFO pad;
    BYTE long_sig[257];
    SECURITY_STATUS ret;

    /* NC-04: RSA PKCS#1 verification error matrix (a)..(f) */
    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptImportKey(prov, 0, BCRYPT_PUBLIC_KEY_BLOB, NULL, &key, signature_pubkey_blob,
                          sizeof(signature_pubkey_blob), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* (a) SHA256 with 20-byte hash -> NTE_INVALID_PARAMETER */
    pad.pszAlgId = BCRYPT_SHA256_ALGORITHM;
    ret = NCryptVerifySignature(key, &pad, sha256_hash, 20, signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "(a) got %#lx\n", ret);

    /* (b) SHA1 with 32-byte hash -> NTE_INVALID_PARAMETER */
    pad.pszAlgId = BCRYPT_SHA1_ALGORITHM;
    ret = NCryptVerifySignature(key, &pad, sha256_hash, 32, signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "(b) got %#lx\n", ret);

    /* (c) BADALG -> NTE_NOT_SUPPORTED */
    pad.pszAlgId = L"BADALG";
    ret = NCryptVerifySignature(key, &pad, sha256_hash, 32, signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_NOT_SUPPORTED, "(c) got %#lx\n", ret);

    /* (d) pszAlgId == NULL */
    pad.pszAlgId = NULL;
    ret = NCryptVerifySignature(key, &pad, sha256_hash, 32, signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == ERROR_SUCCESS || ret == NTE_BAD_SIGNATURE, "(d) got %#lx\n", ret);

    /* (e) cbSignature == cbModulus - 1 -> NTE_INVALID_PARAMETER */
    pad.pszAlgId = BCRYPT_SHA256_ALGORITHM;
    ret = NCryptVerifySignature(key, &pad, sha256_hash, 32, signature_pkcs1_sha256,
                                sizeof(signature_pkcs1_sha256) - 1, NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_INVALID_PARAMETER, "(e) got %#lx\n", ret);

    /* (f) cbSignature == cbModulus + 1 -> NTE_BAD_SIGNATURE */
    memcpy(long_sig, signature_pkcs1_sha256, 256);
    long_sig[256] = 0;
    ret = NCryptVerifySignature(key, &pad, sha256_hash, 32, long_sig, sizeof(long_sig), NCRYPT_PAD_PKCS1_FLAG);
    ok(ret == NTE_BAD_SIGNATURE, "(f) got %#lx\n", ret);

    NCryptFreeObject(key);
    NCryptFreeObject(prov);
}

static void test_enum_providers_and_algorithms(void)
{
    NCRYPT_PROV_HANDLE prov;
    NCryptProviderName *provs = NULL;
    NCryptAlgorithmName *algs = NULL;
    DWORD count = 0, i;
    BOOL found_ksp = FALSE, found_ecdh = FALSE, found_dh = FALSE;
    SECURITY_STATUS ret;

    /* NC-05: NCryptEnumStorageProviders */
    ret = NCryptEnumStorageProviders(NULL, &provs, 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);
    ret = NCryptEnumStorageProviders(&count, NULL, 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);
    ret = NCryptEnumStorageProviders(&count, &provs, 1);
    ok(ret == NTE_BAD_FLAGS, "got %#lx\n", ret);

    ret = NCryptEnumStorageProviders(&count, &provs, NCRYPT_SILENT_FLAG);
    ok(ret == ERROR_SUCCESS && count >= 1 && provs != NULL, "got %#lx, %lu\n", ret, count);
    for (i = 0; i < count; i++)
    {
        if (!wcscmp(provs[i].pszName, MS_KEY_STORAGE_PROVIDER))
        {
            found_ksp = TRUE;
            ok(provs[i].pszComment == NULL, "expected NULL comment\n");
        }
    }
    ok(found_ksp, "MS_KEY_STORAGE_PROVIDER missing\n");
    ret = NCryptFreeBuffer(provs);
    ok(ret == ERROR_SUCCESS, "NCryptFreeBuffer got %#lx\n", ret);

    /* NC-06: NCryptEnumAlgorithms */
    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptEnumAlgorithms(0, 0, &count, &algs, 0);
    ok(ret == NTE_INVALID_HANDLE, "got %#lx\n", ret);
    ret = NCryptEnumAlgorithms(prov, 0, NULL, &algs, 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);
    ret = NCryptEnumAlgorithms(prov, 0, &count, NULL, 0);
    ok(ret == NTE_INVALID_PARAMETER, "got %#lx\n", ret);
    ret = NCryptEnumAlgorithms(prov, 0, &count, &algs, 1);
    ok(ret == NTE_BAD_FLAGS, "got %#lx\n", ret);

    /* Hash operations (0x02) -> NTE_NOT_SUPPORTED in KSP */
    ret = NCryptEnumAlgorithms(prov, NCRYPT_HASH_OPERATION, &count, &algs, 0);
    ok(ret == NTE_NOT_SUPPORTED, "hash ops got %#lx\n", ret);

    /* All algorithms (0) -> 25 KSP entries */
    ret = NCryptEnumAlgorithms(prov, 0, &count, &algs, 0);
    ok(ret == ERROR_SUCCESS && count == 25 && algs != NULL, "all algs got %#lx, %lu\n", ret, count);
    NCryptFreeBuffer(algs);

    /* Secret agreement (0x08): returns DH (0x08) and ECDH* (reported 0x18!) */
    ret = NCryptEnumAlgorithms(prov, NCRYPT_SECRET_AGREEMENT_OPERATION, &count, &algs, 0);
    ok(ret == ERROR_SUCCESS && count == 5, "0x08 got %#lx, %lu\n", ret, count);
    for (i = 0; i < count; i++)
    {
        if (!wcscmp(algs[i].pszName, BCRYPT_DH_ALGORITHM))
        {
            found_dh = TRUE;
            ok(algs[i].dwAlgOperations == 0x08, "DH ops got %#lx\n", algs[i].dwAlgOperations);
        }
        if (!wcscmp(algs[i].pszName, BCRYPT_ECDH_P256_ALGORITHM))
        {
            found_ecdh = TRUE;
            ok(algs[i].dwAlgOperations == 0x18, "ECDH_P256 ops got %#lx\n", algs[i].dwAlgOperations);
        }
    }
    ok(found_dh && found_ecdh, "missing DH/ECDH\n");
    NCryptFreeBuffer(algs);

    /* Signature (0x10): MUST NOT return ECDH* despite ECDH reporting 0x18! */
    ret = NCryptEnumAlgorithms(prov, NCRYPT_SIGNATURE_OPERATION, &count, &algs, 0);
    ok(ret == ERROR_SUCCESS && count >= 6, "0x10 got %#lx, %lu\n", ret, count);
    for (i = 0; i < count; i++)
        ok(wcsncmp(algs[i].pszName, L"ECDH", 4) != 0, "ECDH should not match 0x10 filter\n");
    NCryptFreeBuffer(algs);

    /* Cipher (0x01) -> 6 entries; KDF (0x40) -> 4 entries; KEM (0x80) -> 2 entries */
    ret = NCryptEnumAlgorithms(prov, NCRYPT_CIPHER_OPERATION, &count, &algs, 0);
    ok(ret == ERROR_SUCCESS && count == 6, "0x01 got %#lx, %lu\n", ret, count);
    NCryptFreeBuffer(algs);
    ret = NCryptEnumAlgorithms(prov, NCRYPT_KEY_DERIVATION_OPERATION, &count, &algs, 0);
    ok(ret == ERROR_SUCCESS && count == 4, "0x40 got %#lx, %lu\n", ret, count);
    NCryptFreeBuffer(algs);
    ret = NCryptEnumAlgorithms(prov, NCRYPT_KEY_ENCAPSULATION_OPERATION, &count, &algs, 0);
    ok(ret == ERROR_SUCCESS && count == 2, "0x80 got %#lx, %lu\n", ret, count);
    NCryptFreeBuffer(algs);

    NCryptFreeObject(prov);
}

static void test_secret_agreement_and_derive_key(void)
{
    static const WCHAR * const ecdh_algs[] =
    {
        BCRYPT_ECDH_P256_ALGORITHM, BCRYPT_ECDH_P384_ALGORITHM, BCRYPT_ECDH_P521_ALGORITHM,
    };
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE alice, bob, alice_pub, bob_pub, rsa_key;
    NCRYPT_SECRET_HANDLE sec_a, sec_b;
    BYTE pub_buf[256], out_a[64], out_b[64];
    DWORD pub_len, out_len, usage, i;
    SECURITY_STATUS ret;

    /* NC-07 & NC-08: NCryptSecretAgreement + all 6 NCryptDeriveKey KDFs */
    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* ECDH P-256, P-384, P-521 agreement */
    for (i = 0; i < ARRAY_SIZE(ecdh_algs); i++)
    {
        ret = NCryptCreatePersistedKey(prov, &alice, ecdh_algs[i], NULL, 0, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
        ret = NCryptFinalizeKey(alice, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

        ret = NCryptCreatePersistedKey(prov, &bob, ecdh_algs[i], NULL, 0, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
        ret = NCryptFinalizeKey(bob, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

        pub_len = 0;
        ret = NCryptExportKey(bob, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, pub_buf, sizeof(pub_buf), &pub_len, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
        ret = NCryptImportKey(prov, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, &bob_pub, pub_buf, pub_len, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

        pub_len = 0;
        ret = NCryptExportKey(alice, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, pub_buf, sizeof(pub_buf), &pub_len, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
        ret = NCryptImportKey(prov, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, &alice_pub, pub_buf, pub_len, 0);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

        ret = NCryptSecretAgreement(alice, bob_pub, &sec_a, 0);
        ok(ret == ERROR_SUCCESS, "%s: agree A got %#lx\n", wine_dbgstr_w(ecdh_algs[i]), ret);
        ret = NCryptSecretAgreement(bob, alice_pub, &sec_b, 0);
        ok(ret == ERROR_SUCCESS, "%s: agree B got %#lx\n", wine_dbgstr_w(ecdh_algs[i]), ret);

        /* (e) TRUNCATE (BCRYPT_KDF_RAW_SECRET) */
        out_len = 0;
        ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_RAW_SECRET, NULL, out_a, sizeof(out_a), &out_len, 0);
        ok(ret == ERROR_SUCCESS && out_len >= 32, "RAW A got %#lx, %lu\n", ret, out_len);
        ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_RAW_SECRET, NULL, out_b, sizeof(out_b), &pub_len, 0);
        ok(ret == ERROR_SUCCESS && pub_len == out_len && !memcmp(out_a, out_b, out_len), "RAW mismatch\n");

        if (i == 0)
        {
            /* Test all remaining agreed-secret KDFs on P-256 secrets */
            NCryptBuffer bufs[5];
            NCryptBufferDesc desc;
            DWORD proto = 0x0303;
            BYTE seed48[48];

            /* (a) HASH: default SHA1 + custom SHA256 with prepends/appends + truncation */
            out_len = 0;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_HASH, NULL, NULL, 0, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 20, "HASH default size got %#lx, %lu\n", ret, out_len);

            bufs[0].BufferType = KDF_HASH_ALGORITHM; bufs[0].pvBuffer = (void *)BCRYPT_SHA256_ALGORITHM; bufs[0].cbBuffer = sizeof(BCRYPT_SHA256_ALGORITHM);
            bufs[1].BufferType = KDF_SECRET_PREPEND; bufs[1].pvBuffer = (void *)"pre1"; bufs[1].cbBuffer = 4;
            bufs[2].BufferType = KDF_SECRET_PREPEND; bufs[2].pvBuffer = (void *)"pre2"; bufs[2].cbBuffer = 4;
            bufs[3].BufferType = KDF_SECRET_APPEND;  bufs[3].pvBuffer = (void *)"app";  bufs[3].cbBuffer = 3;
            desc.ulVersion = NCRYPTBUFFER_VERSION; desc.cBuffers = 4; desc.pBuffers = bufs;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_HASH, &desc, out_a, 16, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 16, "HASH trunc A got %#lx, %lu\n", ret, out_len);
            ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_HASH, &desc, out_b, 16, &pub_len, 0);
            ok(ret == ERROR_SUCCESS && !memcmp(out_a, out_b, 16), "HASH mismatch\n");

            /* (b) HMAC: KDF_HMAC_KEY vs KDF_USE_SECRET_AS_HMAC_KEY_FLAG + conflict */
            bufs[0].BufferType = KDF_HASH_ALGORITHM; bufs[0].pvBuffer = (void *)BCRYPT_SHA256_ALGORITHM; bufs[0].cbBuffer = sizeof(BCRYPT_SHA256_ALGORITHM);
            bufs[1].BufferType = KDF_HMAC_KEY; bufs[1].pvBuffer = (void *)"hmac-key"; bufs[1].cbBuffer = 8;
            desc.cBuffers = 2;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_HMAC, &desc, out_a, 32, &out_len, KDF_USE_SECRET_AS_HMAC_KEY_FLAG);
            ok(ret == NTE_INVALID_PARAMETER, "HMAC conflict got %#lx\n", ret);
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_HMAC, &desc, out_a, 32, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 32, "HMAC explicit key got %#lx\n", ret);
            ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_HMAC, &desc, out_b, 32, &pub_len, 0);
            ok(ret == ERROR_SUCCESS && !memcmp(out_a, out_b, 32), "HMAC mismatch\n");
            desc.cBuffers = 1;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_HMAC, &desc, out_a, 32, &out_len, KDF_USE_SECRET_AS_HMAC_KEY_FLAG);
            ok(ret == ERROR_SUCCESS && out_len == 32, "HMAC self-key got %#lx\n", ret);

            /* (d) TLS_PRF: seed validation, output len 48, TLS 1.1 vs TLS 1.2 */
            memset(seed48, 0x33, sizeof(seed48));
            bufs[0].BufferType = KDF_TLS_PRF_LABEL; bufs[0].pvBuffer = (void *)"master secret"; bufs[0].cbBuffer = 13;
            bufs[1].BufferType = KDF_TLS_PRF_SEED;  bufs[1].pvBuffer = seed48; bufs[1].cbBuffer = 31;
            desc.cBuffers = 2;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_TLS_PRF, &desc, out_a, 48, &out_len, 0);
            ok(ret == NTE_INVALID_PARAMETER, "TLS_PRF 31B seed got %#lx\n", ret);
            bufs[1].cbBuffer = 48;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_TLS_PRF, &desc, out_a, 32, &out_len, 0);
            ok(ret == NTE_INVALID_PARAMETER || ret == NTE_BUFFER_TOO_SMALL, "TLS_PRF 32B out got %#lx\n", ret);
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_TLS_PRF, &desc, out_a, 48, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 48, "TLS1.1 PRF A got %#lx\n", ret);
            ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_TLS_PRF, &desc, out_b, 48, &pub_len, 0);
            ok(ret == ERROR_SUCCESS && !memcmp(out_a, out_b, 48), "TLS1.1 PRF mismatch\n");

            bufs[2].BufferType = KDF_TLS_PRF_PROTOCOL; bufs[2].pvBuffer = &proto; bufs[2].cbBuffer = sizeof(proto);
            desc.cBuffers = 3;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_TLS_PRF, &desc, out_a, 48, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 48, "TLS1.2 PRF A got %#lx\n", ret);
            ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_TLS_PRF, &desc, out_b, 48, &pub_len, 0);
            ok(ret == ERROR_SUCCESS && !memcmp(out_a, out_b, 48), "TLS1.2 PRF mismatch\n");

            /* (f) HKDF on agreed secret */
            ret = NCryptSetProperty(sec_a, BCRYPT_HKDF_HASH_ALGORITHM, (BYTE *)BCRYPT_SHA256_ALGORITHM,
                                    sizeof(BCRYPT_SHA256_ALGORITHM), 0);
            ok(ret == ERROR_SUCCESS, "HKDF set hash A got %#lx\n", ret);
            ret = NCryptSetProperty(sec_a, BCRYPT_HKDF_SALT_AND_FINALIZE, (BYTE *)"salt", 4, 0);
            ok(ret == ERROR_SUCCESS, "HKDF finalize A got %#lx\n", ret);
            ret = NCryptSetProperty(sec_b, BCRYPT_HKDF_HASH_ALGORITHM, (BYTE *)BCRYPT_SHA256_ALGORITHM,
                                    sizeof(BCRYPT_SHA256_ALGORITHM), 0);
            ok(ret == ERROR_SUCCESS, "HKDF set hash B got %#lx\n", ret);
            ret = NCryptSetProperty(sec_b, BCRYPT_HKDF_SALT_AND_FINALIZE, (BYTE *)"salt", 4, 0);
            ok(ret == ERROR_SUCCESS, "HKDF finalize B got %#lx\n", ret);
            bufs[0].BufferType = KDF_HKDF_INFO; bufs[0].pvBuffer = (void *)"info"; bufs[0].cbBuffer = 4;
            desc.cBuffers = 1;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_HKDF, &desc, out_a, 42, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 42, "HKDF A got %#lx, %lu\n", ret, out_len);
            ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_HKDF, &desc, out_b, 42, &pub_len, 0);
            ok(ret == ERROR_SUCCESS && !memcmp(out_a, out_b, 42), "HKDF mismatch\n");

            /* (c) SP800_56A_CONCAT: missing required buffers + one-shot consumption! */
            bufs[0].BufferType = KDF_ALGORITHMID; bufs[0].pvBuffer = (void *)"alg"; bufs[0].cbBuffer = 3;
            bufs[1].BufferType = KDF_PARTYUINFO;  bufs[1].pvBuffer = (void *)"u";   bufs[1].cbBuffer = 1;
            desc.cBuffers = 2;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_SP80056A_CONCAT, &desc, out_a, 32, &out_len, 0);
            ok(ret == NTE_INVALID_PARAMETER, "SP80056A missing PartyV got %#lx\n", ret);

            bufs[2].BufferType = KDF_PARTYVINFO;  bufs[2].pvBuffer = (void *)"v";   bufs[2].cbBuffer = 1;
            desc.cBuffers = 3;
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_SP80056A_CONCAT, &desc, out_a, 32, &out_len, 0);
            ok(ret == ERROR_SUCCESS && out_len == 32, "SP80056A A got %#lx\n", ret);
            ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_SP80056A_CONCAT, &desc, out_b, 32, &pub_len, 0);
            ok(ret == ERROR_SUCCESS && !memcmp(out_a, out_b, 32), "SP80056A mismatch\n");

            /* Second DeriveKey on consumed secret MUST fail with NTE_INVALID_HANDLE! */
            ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_SP80056A_CONCAT, &desc, out_a, 32, &out_len, 0);
            ok(ret == NTE_INVALID_HANDLE, "2nd SP80056A on consumed secret got %#lx\n", ret);
        }

        NCryptFreeObject(sec_a);
        NCryptFreeObject(sec_b);
        NCryptFreeObject(alice_pub);
        NCryptFreeObject(bob_pub);

        /* Error checks on first iteration: missing usage flag -> NTE_PERM; bad flags -> NTE_BAD_FLAGS */
        if (i == 0)
        {
            usage = NCRYPT_ALLOW_SIGNING_FLAG;
            ret = NCryptSetProperty(alice, NCRYPT_KEY_USAGE_PROPERTY, (BYTE *)&usage, sizeof(usage), 0);
            ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
            ret = NCryptSecretAgreement(alice, bob, &sec_a, 0);
            ok(ret == NTE_PERM, "missing agreement usage got %#lx\n", ret);
            ret = NCryptSecretAgreement(alice, bob, &sec_a, 1);
            ok(ret == NTE_BAD_FLAGS, "bad flags got %#lx\n", ret);
        }

        NCryptDeleteKey(alice, 0);
        NCryptDeleteKey(bob, 0);
    }

    /* DH 512-bit secret agreement */
    {
        NCRYPT_KEY_HANDLE dh_a, dh_b, dh_a_pub, dh_b_pub;
        BYTE dh_params[256], dh_pub[512], dh_sec_a[64], dh_sec_b[64];
        DWORD dh_bits = 512, dh_plen = 0, dh_publen = 0, dh_slen_a = 0, dh_slen_b = 0;

        ret = NCryptCreatePersistedKey(prov, &dh_a, BCRYPT_DH_ALGORITHM, NULL, 0, 0);
        ok(ret == ERROR_SUCCESS, "DH create A got %#lx\n", ret);
        ret = NCryptSetProperty(dh_a, NCRYPT_LENGTH_PROPERTY, (BYTE *)&dh_bits, sizeof(dh_bits), 0);
        ok(ret == ERROR_SUCCESS, "DH set len A got %#lx\n", ret);
        ret = NCryptFinalizeKey(dh_a, 0);
        ok(ret == ERROR_SUCCESS, "DH finalize A got %#lx\n", ret);

        ret = NCryptGetProperty(dh_a, BCRYPT_DH_PARAMETERS, dh_params, sizeof(dh_params), &dh_plen, 0);
        ok(ret == ERROR_SUCCESS && dh_plen > 0, "DH get params got %#lx, %lu\n", ret, dh_plen);

        ret = NCryptCreatePersistedKey(prov, &dh_b, BCRYPT_DH_ALGORITHM, NULL, 0, 0);
        ok(ret == ERROR_SUCCESS, "DH create B got %#lx\n", ret);
        ret = NCryptSetProperty(dh_b, NCRYPT_LENGTH_PROPERTY, (BYTE *)&dh_bits, sizeof(dh_bits), 0);
        ok(ret == ERROR_SUCCESS, "DH set len B got %#lx\n", ret);
        ret = NCryptSetProperty(dh_b, BCRYPT_DH_PARAMETERS, dh_params, dh_plen, 0);
        ok(ret == ERROR_SUCCESS, "DH set params B got %#lx\n", ret);
        ret = NCryptFinalizeKey(dh_b, 0);
        ok(ret == ERROR_SUCCESS, "DH finalize B got %#lx\n", ret);

        ret = NCryptExportKey(dh_b, 0, BCRYPT_DH_PUBLIC_BLOB, NULL, dh_pub, sizeof(dh_pub), &dh_publen, 0);
        ok(ret == ERROR_SUCCESS, "DH export B got %#lx\n", ret);
        ret = NCryptImportKey(prov, 0, BCRYPT_DH_PUBLIC_BLOB, NULL, &dh_b_pub, dh_pub, dh_publen, 0);
        ok(ret == ERROR_SUCCESS, "DH import B got %#lx\n", ret);

        ret = NCryptExportKey(dh_a, 0, BCRYPT_DH_PUBLIC_BLOB, NULL, dh_pub, sizeof(dh_pub), &dh_publen, 0);
        ok(ret == ERROR_SUCCESS, "DH export A got %#lx\n", ret);
        ret = NCryptImportKey(prov, 0, BCRYPT_DH_PUBLIC_BLOB, NULL, &dh_a_pub, dh_pub, dh_publen, 0);
        ok(ret == ERROR_SUCCESS, "DH import A got %#lx\n", ret);

        ret = NCryptSecretAgreement(dh_a, dh_b_pub, &sec_a, 0);
        ok(ret == ERROR_SUCCESS, "DH agree A got %#lx\n", ret);
        ret = NCryptSecretAgreement(dh_b, dh_a_pub, &sec_b, 0);
        ok(ret == ERROR_SUCCESS, "DH agree B got %#lx\n", ret);

        ret = NCryptDeriveKey(sec_a, BCRYPT_KDF_RAW_SECRET, NULL, dh_sec_a, sizeof(dh_sec_a), &dh_slen_a, 0);
        ok(ret == ERROR_SUCCESS && dh_slen_a == 64, "DH derive A got %#lx, %lu\n", ret, dh_slen_a);
        ret = NCryptDeriveKey(sec_b, BCRYPT_KDF_RAW_SECRET, NULL, dh_sec_b, sizeof(dh_sec_b), &dh_slen_b, 0);
        ok(ret == ERROR_SUCCESS && dh_slen_b == 64 && !memcmp(dh_sec_a, dh_sec_b, 64), "DH secret mismatch\n");

        NCryptFreeObject(sec_a);
        NCryptFreeObject(sec_b);
        NCryptFreeObject(dh_a_pub);
        NCryptFreeObject(dh_b_pub);
        NCryptDeleteKey(dh_a, 0);
        NCryptDeleteKey(dh_b, 0);
    }

    /* RSA key -> NTE_BAD_ALGID */
    ret = NCryptCreatePersistedKey(prov, &rsa_key, BCRYPT_RSA_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(rsa_key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSecretAgreement(rsa_key, rsa_key, &sec_a, 0);
    ok(ret == NTE_BAD_ALGID, "RSA SecretAgreement got %#lx\n", ret);
    NCryptDeleteKey(rsa_key, 0);

    NCryptFreeObject(prov);
}

static void test_key_derivation_all_kdfs(void)
{
    /* RFC 6070 PBKDF2-HMAC-SHA1 Test Vector 1: P="password", S="salt", c=1, dkLen=20 */
    static const BYTE pbkdf2_kat1[20] =
    {
        0x0c,0x60,0xc8,0x0f,0x96,0x1f,0x0e,0x71,0xf3,0xa9,
        0xb5,0x24,0xaf,0x60,0x12,0x06,0x2f,0xe0,0x37,0xa6
    };
    /* RFC 5869 HKDF-SHA256 Test Case 1 */
    static const BYTE hkdf_ikm[22] =
    {
        0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,
        0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b
    };
    static const BYTE hkdf_salt[13] =
    {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c
    };
    static const BYTE hkdf_info[10] =
    {
        0xf0,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9
    };
    static const BYTE hkdf_kat_okm[42] =
    {
        0x3c,0xb2,0x5f,0x25,0xfa,0xac,0xd5,0x7a,0x90,0x43,0x4f,0x64,0xd0,0x36,0x2f,0x2a,
        0x2d,0x2d,0x0a,0x90,0xcf,0x1a,0x5a,0x4c,0x5d,0xb0,0x2d,0x56,0xec,0xc4,0xc5,0xbf,
        0x34,0x00,0x72,0x08,0xd5,0xb8,0x87,0x18,0x58,0x65
    };
    static const BYTE hkdf_kat_prk[32] =
    {
        0x07,0x77,0x09,0x36,0x2c,0x2e,0x32,0xdf,0x0d,0xdc,0x3f,0x0d,0xc4,0x7b,0xba,0x63,
        0x90,0xb6,0xc7,0x3b,0xb5,0x0f,0x9c,0x31,0x22,0xec,0x84,0x4a,0xd7,0xc2,0xb3,0xe5
    };
    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE key;
    NCryptBuffer bufs[5];
    NCryptBufferDesc desc;
    BYTE out[64], out2[64];
    DWORD out_len = 0, bits;
    ULONGLONG iters;
    SECURITY_STATUS ret;

    /* NC-09: Strict router precedence + all 7 key-handle KDFs */
    ret = NCryptOpenStorageProvider(&prov, NULL, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    ret = NCryptKeyDerivation(0, NULL, out, sizeof(out), NULL, 0);
    ok(ret == NTE_INVALID_PARAMETER, "NULL pcbResult with bad hKey must be INVALID_PARAMETER, got %#lx\n", ret);
    ret = NCryptKeyDerivation(prov, NULL, NULL, sizeof(out), &out_len, 0);
    ok(ret == NTE_INVALID_PARAMETER, "NULL pbDerivedKey with bad hKey got %#lx\n", ret);
    ret = NCryptKeyDerivation(prov, NULL, out, 0, &out_len, 0);
    ok(ret == NTE_INVALID_PARAMETER, "cbDerivedKey=0 with bad hKey got %#lx\n", ret);
    ret = NCryptKeyDerivation(prov, NULL, out, 16, &out_len, 0);
    ok(ret == NTE_INVALID_HANDLE, "prov handle as hKey got %#lx\n", ret);
    ret = NCryptKeyDerivation(0, NULL, out, 16, &out_len, 0);
    ok(ret == NTE_INVALID_HANDLE, "NULL hKey got %#lx\n", ret);

    /* Non-KDF key (AES) -> NTE_NOT_SUPPORTED */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    desc.ulVersion = NCRYPTBUFFER_VERSION; desc.cBuffers = 0; desc.pBuffers = NULL;
    ret = NCryptKeyDerivation(key, &desc, out, 16, &out_len, 0);
    ok(ret == NTE_NOT_SUPPORTED, "AES KeyDerivation got %#lx\n", ret);
    NCryptDeleteKey(key, 0);

    /* 1. SP800_108_CTR_HMAC */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_SP800108_CTR_HMAC_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)"0123456789abcdef", 16, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    bufs[0].BufferType = KDF_LABEL;   bufs[0].pvBuffer = (void *)"label";   bufs[0].cbBuffer = 5;
    bufs[1].BufferType = KDF_CONTEXT; bufs[1].pvBuffer = (void *)"context"; bufs[1].cbBuffer = 7;
    desc.ulVersion = NCRYPTBUFFER_VERSION; desc.cBuffers = 2; desc.pBuffers = bufs;
    ret = NCryptKeyDerivation(key, &desc, out, 32, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 32, "SP800_108 LABEL+CTX got %#lx, %lu\n", ret, out_len);

    /* GENERIC_PARAMETER with embedded 0x00 must match LABEL || 0x00 || CONTEXT identically! */
    bufs[0].BufferType = KDF_GENERIC_PARAMETER;
    bufs[0].pvBuffer = (void *)"label\0context";
    bufs[0].cbBuffer = 13;
    desc.cBuffers = 1;
    ret = NCryptKeyDerivation(key, &desc, out2, 32, &out_len, 0);
    ok(ret == ERROR_SUCCESS && !memcmp(out, out2, 32), "SP800_108 GENERIC vs LABEL+CTX mismatch\n");

    /* KDF_KEYBITLENGTH too small -> NTE_BUFFER_TOO_SMALL */
    bits = 256;
    bufs[1].BufferType = KDF_KEYBITLENGTH; bufs[1].pvBuffer = &bits; bufs[1].cbBuffer = sizeof(bits);
    desc.cBuffers = 2;
    ret = NCryptKeyDerivation(key, &desc, out2, 16, &out_len, 0);
    ok(ret == NTE_BUFFER_TOO_SMALL, "SP800_108 keybitlen small got %#lx\n", ret);
    NCryptDeleteKey(key, 0);

    /* 2. SP800_56A_CONCAT (reusable!) */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_SP80056A_CONCAT_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)"shared-secret", 13, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    bufs[0].BufferType = KDF_HASH_ALGORITHM; bufs[0].pvBuffer = (void *)BCRYPT_SHA256_ALGORITHM; bufs[0].cbBuffer = sizeof(BCRYPT_SHA256_ALGORITHM);
    bufs[1].BufferType = KDF_GENERIC_PARAMETER; bufs[1].pvBuffer = (void *)"otherinfo"; bufs[1].cbBuffer = 9;
    desc.cBuffers = 2;
    ret = NCryptKeyDerivation(key, &desc, out, 32, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 32, "SP800_56A call 1 got %#lx\n", ret);
    ret = NCryptKeyDerivation(key, &desc, out2, 32, &out_len, 0);
    ok(ret == ERROR_SUCCESS && !memcmp(out, out2, 32), "SP800_56A reusable call 2 failed\n");
    NCryptDeleteKey(key, 0);

    /* 3. PBKDF2 (RFC 6070 KAT + invalid iteration tests) */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_PBKDF2_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)"password", 8, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    iters = 1;
    bufs[0].BufferType = KDF_HASH_ALGORITHM;  bufs[0].pvBuffer = (void *)BCRYPT_SHA1_ALGORITHM; bufs[0].cbBuffer = sizeof(BCRYPT_SHA1_ALGORITHM);
    bufs[1].BufferType = KDF_SALT;            bufs[1].pvBuffer = (void *)"salt"; bufs[1].cbBuffer = 4;
    bufs[2].BufferType = KDF_ITERATION_COUNT; bufs[2].pvBuffer = &iters; bufs[2].cbBuffer = sizeof(iters);
    desc.cBuffers = 3;
    ret = NCryptKeyDerivation(key, &desc, out, 20, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 20 && !memcmp(out, pbkdf2_kat1, 20), "PBKDF2 KAT1 got %#lx\n", ret);

    iters = 0;
    ret = NCryptKeyDerivation(key, &desc, out, 20, &out_len, 0);
    ok(ret == NTE_INVALID_PARAMETER, "PBKDF2 0 iters got %#lx\n", ret);
    iters = 1;
    bufs[2].cbBuffer = 4; /* must be 8-byte ULONGLONG */
    ret = NCryptKeyDerivation(key, &desc, out, 20, &out_len, 0);
    ok(ret == NTE_INVALID_PARAMETER, "PBKDF2 4-byte iters got %#lx\n", ret);
    NCryptDeleteKey(key, 0);

    /* 4. CAPI_KDF with BCRYPT_CAPI_AES_FLAG */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_CAPI_KDF_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)"test", 4, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    bufs[0].BufferType = KDF_HASH_ALGORITHM; bufs[0].pvBuffer = (void *)BCRYPT_SHA1_ALGORITHM; bufs[0].cbBuffer = sizeof(BCRYPT_SHA1_ALGORITHM);
    desc.cBuffers = 1;
    ret = NCryptKeyDerivation(key, &desc, out, 16, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 16, "CAPI_KDF raw got %#lx\n", ret);
    ret = NCryptKeyDerivation(key, &desc, out2, 16, &out_len, BCRYPT_CAPI_AES_FLAG);
    ok(ret == ERROR_SUCCESS && out_len == 16 && memcmp(out, out2, 16) != 0, "CAPI_KDF AES flag got %#lx\n", ret);
    NCryptDeleteKey(key, 0);

    /* 5 & 6. TLS1_1_KDF and TLS1_2_KDF */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_TLS1_1_KDF_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)"premaster-secret", 16, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    bufs[0].BufferType = KDF_TLS_PRF_LABEL; bufs[0].pvBuffer = (void *)"key expansion"; bufs[0].cbBuffer = 13;
    bufs[1].BufferType = KDF_TLS_PRF_SEED;  bufs[1].pvBuffer = (void *)"0123456789abcdef"; bufs[1].cbBuffer = 16;
    desc.cBuffers = 2;
    ret = NCryptKeyDerivation(key, &desc, out, 64, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 64, "TLS1_1_KDF got %#lx, %lu\n", ret, out_len);
    NCryptDeleteKey(key, 0);

    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_TLS1_2_KDF_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)"premaster-secret", 16, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    bufs[2].BufferType = KDF_HASH_ALGORITHM; bufs[2].pvBuffer = (void *)BCRYPT_SHA256_ALGORITHM; bufs[2].cbBuffer = sizeof(BCRYPT_SHA256_ALGORITHM);
    desc.cBuffers = 3;
    ret = NCryptKeyDerivation(key, &desc, out, 64, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 64, "TLS1_2_KDF got %#lx, %lu\n", ret, out_len);
    NCryptDeleteKey(key, 0);

    /* 7. HKDF (RFC 5869 Test Case 1 + HkdfPrkAndFinalize + lifecycle error checks) */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_HKDF_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)hkdf_ikm, sizeof(hkdf_ikm), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* Finalize before setting hash -> NTE_INVALID_PARAMETER */
    ret = NCryptSetProperty(key, BCRYPT_HKDF_SALT_AND_FINALIZE, (BYTE *)hkdf_salt, sizeof(hkdf_salt), 0);
    ok(ret == NTE_INVALID_PARAMETER, "HKDF finalize before hash got %#lx\n", ret);

    ret = NCryptSetProperty(key, BCRYPT_HKDF_HASH_ALGORITHM, (BYTE *)BCRYPT_SHA256_ALGORITHM,
                            sizeof(BCRYPT_SHA256_ALGORITHM), 0);
    ok(ret == ERROR_SUCCESS, "HKDF set hash got %#lx\n", ret);
    ret = NCryptSetProperty(key, BCRYPT_HKDF_SALT_AND_FINALIZE, (BYTE *)hkdf_salt, sizeof(hkdf_salt), 0);
    ok(ret == ERROR_SUCCESS, "HKDF SaltAndFinalize got %#lx\n", ret);
    /* Double finalize rejected */
    ret = NCryptSetProperty(key, BCRYPT_HKDF_SALT_AND_FINALIZE, (BYTE *)hkdf_salt, sizeof(hkdf_salt), 0);
    ok(ret == NTE_INVALID_PARAMETER, "HKDF double finalize got %#lx\n", ret);

    bufs[0].BufferType = KDF_HKDF_INFO; bufs[0].pvBuffer = (void *)hkdf_info; bufs[0].cbBuffer = sizeof(hkdf_info);
    desc.cBuffers = 1;
    ret = NCryptKeyDerivation(key, &desc, out, 42, &out_len, 0);
    ok(ret == ERROR_SUCCESS && out_len == 42 && !memcmp(out, hkdf_kat_okm, 42), "HKDF RFC5869 TC1 mismatch\n");
    NCryptDeleteKey(key, 0);

    /* HkdfPrkAndFinalize: non-NULL input rejected, NULL/0 produces exact same OKM */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_HKDF_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_KDF_SECRET_VALUE, (BYTE *)hkdf_kat_prk, sizeof(hkdf_kat_prk), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, BCRYPT_HKDF_HASH_ALGORITHM, (BYTE *)BCRYPT_SHA256_ALGORITHM,
                            sizeof(BCRYPT_SHA256_ALGORITHM), 0);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptSetProperty(key, BCRYPT_HKDF_PRK_AND_FINALIZE, (BYTE *)"bad", 3, 0);
    ok(ret == NTE_INVALID_PARAMETER, "PRK non-NULL input got %#lx\n", ret);
    ret = NCryptSetProperty(key, BCRYPT_HKDF_PRK_AND_FINALIZE, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "PRK finalize got %#lx\n", ret);
    ret = NCryptKeyDerivation(key, &desc, out2, 42, &out_len, 0);
    ok(ret == ERROR_SUCCESS && !memcmp(out2, hkdf_kat_okm, 42), "HKDF PRK TC1 mismatch\n");
    NCryptDeleteKey(key, 0);

    NCryptFreeObject(prov);
}

static LONG custom_alloc_calls, custom_free_calls;

static LPVOID WINAPI test_dpapi_alloc(SIZE_T cb)
{
    InterlockedIncrement(&custom_alloc_calls);
    return malloc(cb);
}

static VOID WINAPI test_dpapi_free(LPVOID pv)
{
    InterlockedIncrement(&custom_free_calls);
    free(pv);
}

static void test_dpapi_ng_descriptors(void)
{
    NCRYPT_DESCRIPTOR_HANDLE desc = NULL;
    NCRYPT_ALLOC_PARA para = { sizeof(NCRYPT_ALLOC_PARA), test_dpapi_alloc, test_dpapi_free };
    WCHAR *info = NULL;
    WCHAR qbuf[128];
    SIZE_T qlen = 0;
    SECURITY_STATUS ret;

    /* NC-10: Descriptor parser & GetProtectionDescriptorInfo */
    ret = NCryptCreateProtectionDescriptor(NULL, 0, &desc);
    ok(ret == NTE_INVALID_PARAMETER, "NULL str got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"", 0, &desc);
    ok(ret == NTE_INVALID_PARAMETER, "empty str got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user", 0, NULL);
    ok(ret == NTE_INVALID_PARAMETER, "NULL out got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user", 0x100, &desc);
    ok(ret == NTE_BAD_FLAGS, "bad flags got %#lx\n", ret);

    /* Invalid syntax cases -> NTE_BAD_DATA */
    ret = NCryptCreateProtectionDescriptor(L"LOCAL", 0, &desc);
    ok(ret == NTE_BAD_DATA, "missing '=' got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=", 0, &desc);
    ok(ret == NTE_BAD_DATA, "empty val got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=\"user", 0, &desc);
    ok(ret == NTE_BAD_DATA, "unterminated quote got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LO\"CAL=user", 0, &desc);
    ok(ret == NTE_BAD_DATA, "quote in type got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=us\"er", 0, &desc);
    ok(ret == NTE_BAD_DATA, "quote in unquoted val got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user or LOCAL=machine", 0, &desc);
    ok(ret == NTE_BAD_DATA, "lowercase or got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user and LOCAL=machine", 0, &desc);
    ok(ret == NTE_BAD_DATA, "lowercase and got %#lx\n", ret);
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user OR", 0, &desc);
    ok(ret == NTE_BAD_DATA, "trailing OR got %#lx\n", ret);
    /* 9 OR clauses -> NTE_BAD_DATA */
    ret = NCryptCreateProtectionDescriptor(
        L"LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user",
        0, &desc);
    ok(ret == NTE_BAD_DATA, "9 OR clauses got %#lx\n", ret);
    /* 9 AND rules -> NTE_BAD_DATA */
    ret = NCryptCreateProtectionDescriptor(
        L"LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user",
        0, &desc);
    ok(ret == NTE_BAD_DATA, "9 AND rules got %#lx\n", ret);
    /* 2 CERTIFICATE rules -> NTE_NOT_SUPPORTED */
    ret = NCryptCreateProtectionDescriptor(L"CERTIFICATE=HashId:0102 OR CERTIFICATE=HashId:0304", 0, &desc);
    ok(ret == NTE_NOT_SUPPORTED, "2 CERTIFICATE rules got %#lx\n", ret);

    /* Valid 8 OR clauses and 8 AND rules */
    ret = NCryptCreateProtectionDescriptor(
        L"LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=user OR LOCAL=machine",
        0, &desc);
    ok(ret == ERROR_SUCCESS && desc != NULL, "8 OR clauses got %#lx\n", ret);
    NCryptCloseProtectionDescriptor(desc);

    ret = NCryptCreateProtectionDescriptor(
        L"LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=user AND LOCAL=machine",
        0, &desc);
    ok(ret == ERROR_SUCCESS && desc != NULL, "8 AND rules got %#lx\n", ret);
    NCryptCloseProtectionDescriptor(desc);

    /* Quoted value + GetProtectionDescriptorInfo with default & custom allocator + error cases */
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=\"user\"", 0, &desc);
    ok(ret == ERROR_SUCCESS && desc != NULL, "quoted LOCAL=user got %#lx\n", ret);

    ret = NCryptGetProtectionDescriptorInfo(desc, NULL, 99, (void **)&info);
    ok(ret == NTE_NOT_SUPPORTED, "bad dwInfoType got %#lx\n", ret);
    ret = NCryptGetProtectionDescriptorInfo(NULL, NULL, NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING, (void **)&info);
    ok(ret == NTE_INVALID_HANDLE, "NULL desc got %#lx\n", ret);

    ret = NCryptGetProtectionDescriptorInfo(desc, NULL, NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING, (void **)&info);
    ok(ret == ERROR_SUCCESS && info != NULL && !wcscmp(info, L"LOCAL=user"),
       "GetInfo got %#lx, %s\n", ret, wine_dbgstr_w(info));
    LocalFree(info);

    custom_alloc_calls = 0;
    ret = NCryptGetProtectionDescriptorInfo(desc, &para, NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING, (void **)&info);
    ok(ret == ERROR_SUCCESS && info != NULL && custom_alloc_calls == 1 && !wcscmp(info, L"LOCAL=user"),
       "custom GetInfo got %#lx\n", ret);
    test_dpapi_free(info);
    ret = NCryptCloseProtectionDescriptor(desc);
    ok(ret == ERROR_SUCCESS, "Close got %#lx\n", ret);
    ret = NCryptCloseProtectionDescriptor(desc);
    ok(ret == NTE_INVALID_HANDLE, "double Close got %#lx\n", ret);

    /* NC-11: Named descriptors */
    ret = NCryptRegisterProtectionDescriptorName(L"WineTestNamedDesc", L"LOCAL=user", 0);
    ok(ret == ERROR_SUCCESS, "RegisterName got %#lx\n", ret);

    qlen = 0;
    ret = NCryptQueryProtectionDescriptorName(L"WineTestNamedDesc", NULL, &qlen, 0);
    ok(ret == ERROR_SUCCESS && qlen == wcslen(L"LOCAL=user") + 1, "QueryName size got %#lx, %Iu\n", ret, qlen);

    qlen = 3;
    ret = NCryptQueryProtectionDescriptorName(L"WineTestNamedDesc", qbuf, &qlen, 0);
    ok(ret == NTE_BUFFER_TOO_SMALL && qlen == wcslen(L"LOCAL=user") + 1, "QueryName small got %#lx\n", ret);

    qlen = ARRAY_SIZE(qbuf);
    ret = NCryptQueryProtectionDescriptorName(L"WineTestNamedDesc", qbuf, &qlen, 0);
    ok(ret == ERROR_SUCCESS && !wcscmp(qbuf, L"LOCAL=user"), "QueryName got %#lx\n", ret);

    ret = NCryptCreateProtectionDescriptor(L"WineTestNamedDesc", NCRYPT_NAMED_DESCRIPTOR_FLAG, &desc);
    ok(ret == ERROR_SUCCESS && desc != NULL, "Create named desc got %#lx\n", ret);
    NCryptCloseProtectionDescriptor(desc);

    ret = NCryptRegisterProtectionDescriptorName(L"WineTestNamedDesc", NULL, 0);
    ok(ret == ERROR_SUCCESS, "UnregisterName got %#lx\n", ret);
    qlen = ARRAY_SIZE(qbuf);
    ret = NCryptQueryProtectionDescriptorName(L"WineTestNamedDesc", qbuf, &qlen, 0);
    ok(ret != ERROR_SUCCESS, "deleted name still resolved (%#lx)\n", ret);
}

static void test_dpapi_ng_oneshot(void)
{
    static const WCHAR * const descs[] =
    {
        L"LOCAL=user",
        L"LOCAL=machine",
        L"LOCAL=user AND LOCAL=machine",
        L"LOCAL=user OR LOCAL=machine",
    };
    static const ULONG sizes[] = { 1, 16, 4097 };
    NCRYPT_ALLOC_PARA para = { sizeof(NCRYPT_ALLOC_PARA), test_dpapi_alloc, test_dpapi_free };
    NCRYPT_DESCRIPTOR_HANDLE desc, out_desc;
    BYTE *plain, *blob = NULL, *unp = NULL;
    ULONG blob_len = 0, unp_len = 0, i, j, k;
    SECURITY_STATUS ret;

    /* NC-12: One-shot NCryptProtectSecret / NCryptUnprotectSecret */
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user", 0, &desc);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* Validation checks */
    ret = NCryptProtectSecret(desc, 0, NULL, 0, NULL, NULL, &blob, &blob_len);
    ok(ret == NTE_INVALID_PARAMETER, "NULL data got %#lx\n", ret);
    ret = NCryptProtectSecret(desc, 1, (const BYTE *)"a", 1, NULL, NULL, &blob, &blob_len);
    ok(ret == NTE_BAD_FLAGS, "bad flags got %#lx\n", ret);
    ret = NCryptUnprotectSecret(NULL, 0, (const BYTE *)"\x30\x02\x05\x00", 4, NULL, NULL, &unp, &unp_len);
    ok(ret == NTE_BAD_DATA, "garbage ASN.1 got %#lx\n", ret);
    ret = NCryptUnprotectSecret(NULL, 0, NULL, 0, NULL, NULL, &unp, &unp_len);
    ok(ret == NTE_INVALID_PARAMETER, "NULL blob got %#lx\n", ret);
    ret = NCryptUnprotectSecret(NULL, 0x100, (const BYTE *)"\x30", 1, NULL, NULL, &unp, &unp_len);
    ok(ret == NTE_BAD_FLAGS, "bad unprotect flags got %#lx\n", ret);
    NCryptCloseProtectionDescriptor(desc);

    for (i = 0; i < ARRAY_SIZE(descs); i++)
    {
        ret = NCryptCreateProtectionDescriptor(descs[i], 0, &desc);
        ok(ret == ERROR_SUCCESS, "%s: got %#lx\n", wine_dbgstr_w(descs[i]), ret);

        for (j = 0; j < ARRAY_SIZE(sizes); j++)
        {
            ULONG sz = sizes[j];
            BOOL use_custom = (j == 1);
            plain = malloc(sz);
            for (k = 0; k < sz; k++) plain[k] = (BYTE)(k * 31 + i + j);

            custom_alloc_calls = 0;
            blob = NULL; blob_len = 0;
            ret = NCryptProtectSecret(desc, 0, plain, sz, use_custom ? &para : NULL, NULL, &blob, &blob_len);
            ok(ret == ERROR_SUCCESS && blob != NULL && blob_len > sz, "%s sz=%lu protect got %#lx\n",
               wine_dbgstr_w(descs[i]), sz, ret);
            if (use_custom) ok(custom_alloc_calls >= 1, "custom alloc not invoked\n");

            /* NCRYPT_UNPROTECT_NO_DECRYPT reconstructs descriptor without decrypting */
            out_desc = NULL; unp = (BYTE *)0x1; unp_len = 99;
            ret = NCryptUnprotectSecret(&out_desc, NCRYPT_UNPROTECT_NO_DECRYPT, blob, blob_len, NULL, NULL, &unp, &unp_len);
            ok(ret == ERROR_SUCCESS && out_desc != NULL && unp == NULL && unp_len == 0,
               "NO_DECRYPT got %#lx\n", ret);
            if (out_desc)
            {
                WCHAR *info = NULL;
                ret = NCryptGetProtectionDescriptorInfo(out_desc, NULL, NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING, (void **)&info);
                ok(ret == ERROR_SUCCESS && info != NULL, "reconstructed info got %#lx\n", ret);
                LocalFree(info);
                NCryptCloseProtectionDescriptor(out_desc);
            }

            /* Normal unprotect */
            out_desc = NULL; unp = NULL; unp_len = 0;
            ret = NCryptUnprotectSecret(&out_desc, 0, blob, blob_len, use_custom ? &para : NULL, NULL, &unp, &unp_len);
            ok(ret == ERROR_SUCCESS && unp_len == sz && !memcmp(unp, plain, sz),
               "%s sz=%lu unprotect got %#lx, %lu\n", wine_dbgstr_w(descs[i]), sz, ret, unp_len);
            if (out_desc) NCryptCloseProtectionDescriptor(out_desc);
            if (use_custom) test_dpapi_free(unp); else LocalFree(unp);

            /* Tamper test on tag (last byte) and ciphertext byte -> NTE_DECRYPTION_FAILURE */
            if (j == 1)
            {
                blob[blob_len - 1] ^= 0x01;
                ret = NCryptUnprotectSecret(NULL, 0, blob, blob_len, NULL, NULL, &unp, &unp_len);
                ok(ret == NTE_DECRYPTION_FAILURE, "tampered tag got %#lx\n", ret);
                blob[blob_len - 1] ^= 0x01;

                blob[blob_len - 18] ^= 0x80;
                ret = NCryptUnprotectSecret(NULL, 0, blob, blob_len, NULL, NULL, &unp, &unp_len);
                ok(ret == NTE_DECRYPTION_FAILURE, "tampered ct got %#lx\n", ret);
                blob[blob_len - 18] ^= 0x80;

                /* Truncated blob -> NTE_BAD_DATA */
                ret = NCryptUnprotectSecret(NULL, 0, blob, blob_len - 5, NULL, NULL, &unp, &unp_len);
                ok(ret == NTE_BAD_DATA, "truncated blob got %#lx\n", ret);
            }

            if (use_custom) test_dpapi_free(blob); else LocalFree(blob);
            free(plain);
        }

        NCryptCloseProtectionDescriptor(desc);
    }
}

struct stream_accum
{
    BYTE                    *data;
    SIZE_T                   len;
    SIZE_T                   cap;
    DWORD                    calls;
    BOOL                     saw_final;
    NCRYPT_DESCRIPTOR_HANDLE desc;
    SECURITY_STATUS          force_error;
};

static SECURITY_STATUS WINAPI stream_cb(void *ctxt, const BYTE *pbData, SIZE_T cbData, BOOL fFinal)
{
    struct stream_accum *a = (struct stream_accum *)ctxt;
    a->calls++;
    if (a->force_error) return a->force_error;
    if (cbData)
    {
        if (a->len + cbData > a->cap)
        {
            SIZE_T ncap = max(a->cap * 2, a->len + cbData + 256);
            a->data = realloc(a->data, ncap);
            a->cap = ncap;
        }
        memcpy(a->data + a->len, pbData, cbData);
        a->len += cbData;
    }
    if (fFinal) a->saw_final = TRUE;
    return ERROR_SUCCESS;
}

static SECURITY_STATUS WINAPI stream_cb_ex(void *ctxt, const BYTE *pbData, SIZE_T cbData,
                                           NCRYPT_DESCRIPTOR_HANDLE hDesc, BOOL fFinal)
{
    struct stream_accum *a = (struct stream_accum *)ctxt;
    if (hDesc) a->desc = hDesc;
    return stream_cb(ctxt, pbData, cbData, fFinal);
}

static void test_dpapi_ng_streaming(void)
{
    static const SIZE_T feed_steps[] = { 1, 7, 4096 };
    NCRYPT_DESCRIPTOR_HANDLE desc = NULL;
    NCRYPT_STREAM_HANDLE sh = NULL;
    NCRYPT_PROTECT_STREAM_INFO sinfo;
    NCRYPT_PROTECT_STREAM_INFO_EX sinfo_ex;
    struct stream_accum enc, dec;
    const SIZE_T total_pt = 1 + 17 + 4096 + 10000;
    BYTE *plain = malloc(total_pt), *oneshot_blob = NULL, *oneshot_pt = NULL;
    ULONG oneshot_len = 0, oneshot_pt_len = 0;
    SIZE_T i, off;
    SECURITY_STATUS ret;

    for (i = 0; i < total_pt; i++) plain[i] = (BYTE)((i * 13 + 7) & 0xff);

    /* NC-13: Streaming Protect/Unprotect + OpenToUnprotectEx + full cross-compat */
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user AND LOCAL=machine", 0, &desc);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);

    /* (a) OpenToProtect MUST emit CMS header inside callback before first Update! */
    memset(&enc, 0, sizeof(enc));
    sinfo.pfnStreamOutput = stream_cb;
    sinfo.pvCallbackCtxt = &enc;
    ret = NCryptStreamOpenToProtect(desc, 0, NULL, &sinfo, &sh);
    ok(ret == ERROR_SUCCESS && sh != NULL, "OpenToProtect got %#lx\n", ret);
    ok(enc.calls == 1 && enc.len > 0 && !enc.saw_final && enc.data[0] == 0x30,
       "expected immediate CMS header emission (calls=%lu, len=%Iu)\n", enc.calls, enc.len);

    /* (b) Stream multi-chunk payload: 1B + 17B + 4096B + 10000B + 0B final flush */
    ret = NCryptStreamUpdate(sh, plain, 1, FALSE);
    ok(ret == ERROR_SUCCESS, "update 1B got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, plain + 1, 17, FALSE);
    ok(ret == ERROR_SUCCESS, "update 17B got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, plain + 18, 4096, FALSE);
    ok(ret == ERROR_SUCCESS, "update 4096B got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, plain + 4114, 10000, FALSE);
    ok(ret == ERROR_SUCCESS, "update 10000B got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, NULL, 0, TRUE);
    ok(ret == ERROR_SUCCESS && enc.saw_final, "final 0B flush got %#lx\n", ret);

    /* (d) Post-fFinal NCryptStreamUpdate MUST return NTE_INVALID_HANDLE */
    ret = NCryptStreamUpdate(sh, plain, 1, TRUE);
    ok(ret == NTE_INVALID_HANDLE, "post-final update got %#lx\n", ret);
    ret = NCryptStreamClose(sh);
    ok(ret == ERROR_SUCCESS, "Close got %#lx\n", ret);
    ret = NCryptStreamClose(sh);
    ok(ret == NTE_INVALID_HANDLE, "double Close got %#lx\n", ret);

    /* Unprotect streamed blob via one-shot NCryptUnprotectSecret! */
    ret = NCryptUnprotectSecret(NULL, 0, enc.data, (ULONG)enc.len, NULL, NULL, &oneshot_pt, &oneshot_pt_len);
    ok(ret == ERROR_SUCCESS && oneshot_pt_len == total_pt && !memcmp(oneshot_pt, plain, total_pt),
       "stream->oneshot cross-compat got %#lx, %lu\n", ret, oneshot_pt_len);
    LocalFree(oneshot_pt);

    /* Unprotect streamed blob via NCryptStreamOpenToUnprotect feeding 1B, 7B, and 4096B chunks */
    for (i = 0; i < ARRAY_SIZE(feed_steps); i++)
    {
        SIZE_T step = feed_steps[i];
        memset(&dec, 0, sizeof(dec));
        sinfo.pfnStreamOutput = stream_cb;
        sinfo.pvCallbackCtxt = &dec;
        ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
        ok(ret == ERROR_SUCCESS, "OpenToUnprotect got %#lx\n", ret);

        for (off = 0; off < enc.len; off += step)
        {
            SIZE_T chunk = min(step, enc.len - off);
            BOOL fin = (off + chunk == enc.len);
            ret = NCryptStreamUpdate(sh, enc.data + off, chunk, fin);
            ok(ret == ERROR_SUCCESS, "unprotect step=%Iu off=%Iu got %#lx\n", step, off, ret);
            if (ret != ERROR_SUCCESS) break;
        }
        ok(dec.saw_final && dec.len == total_pt && !memcmp(dec.data, plain, total_pt),
           "stream unprotect step=%Iu mismatch (len=%Iu)\n", step, dec.len);
        NCryptStreamClose(sh);
        free(dec.data);
    }

    /* (f) Tampered GCM tag in streamed blob -> NTE_DECRYPTION_FAILURE */
    enc.data[enc.len - 11] ^= 0xff; /* last byte before 5 EOC pairs (10 zero bytes) */
    memset(&dec, 0, sizeof(dec));
    sinfo.pfnStreamOutput = stream_cb;
    sinfo.pvCallbackCtxt = &dec;
    ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, enc.data, enc.len, TRUE);
    ok(ret == NTE_DECRYPTION_FAILURE, "tampered stream tag got %#lx\n", ret);
    NCryptStreamClose(sh);
    free(dec.data);

    /* (c) One-shot protect (definite-length) -> StreamOpenToUnprotect & StreamOpenToUnprotectEx */
    ret = NCryptProtectSecret(desc, 0, plain, 500, NULL, NULL, &oneshot_blob, &oneshot_len);
    ok(ret == ERROR_SUCCESS, "oneshot protect got %#lx\n", ret);

    memset(&dec, 0, sizeof(dec));
    sinfo_ex.pfnStreamOutputEx = stream_cb_ex;
    sinfo_ex.pvCallbackCtxt = &dec;
    ret = NCryptStreamOpenToUnprotectEx(&sinfo_ex, 0, NULL, &sh);
    ok(ret == ERROR_SUCCESS, "OpenToUnprotectEx got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, oneshot_blob, 50, FALSE);
    ok(ret == ERROR_SUCCESS, "Ex chunk1 got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, oneshot_blob + 50, oneshot_len - 50, TRUE);
    ok(ret == ERROR_SUCCESS && dec.saw_final && dec.len == 500 && !memcmp(dec.data, plain, 500),
       "oneshot->streamEx cross-compat got %#lx, %Iu\n", ret, dec.len);
    ok(dec.desc != NULL, "expected descriptor delivered via Ex callback\n");
    if (dec.desc)
    {
        WCHAR *info = NULL;
        ret = NCryptGetProtectionDescriptorInfo(dec.desc, NULL, NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING, (void **)&info);
        ok(ret == ERROR_SUCCESS && info && !wcscmp(info, L"LOCAL=userANDLOCAL=machine"),
           "Ex desc info got %#lx, %s\n", ret, wine_dbgstr_w(info));
        LocalFree(info);
        NCryptCloseProtectionDescriptor(dec.desc);
    }
    NCryptStreamClose(sh);
    free(dec.data);

    /* OpenToUnprotectEx with NCRYPT_UNPROTECT_NO_DECRYPT */
    memset(&dec, 0, sizeof(dec));
    sinfo_ex.pfnStreamOutputEx = stream_cb_ex;
    sinfo_ex.pvCallbackCtxt = &dec;
    ret = NCryptStreamOpenToUnprotectEx(&sinfo_ex, NCRYPT_UNPROTECT_NO_DECRYPT, NULL, &sh);
    ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
    ret = NCryptStreamUpdate(sh, oneshot_blob, oneshot_len, TRUE);
    ok(ret == ERROR_SUCCESS && dec.desc != NULL && dec.len == 0, "Ex NO_DECRYPT got %#lx\n", ret);
    if (dec.desc) NCryptCloseProtectionDescriptor(dec.desc);
    NCryptStreamClose(sh);

    /* (e) Callback error propagation */
    memset(&dec, 0, sizeof(dec));
    dec.force_error = E_ABORT;
    sinfo.pfnStreamOutput = stream_cb;
    sinfo.pvCallbackCtxt = &dec;
    ret = NCryptStreamOpenToProtect(desc, 0, NULL, &sinfo, &sh);
    ok(ret == E_ABORT && sh == NULL, "callback error propagation got %#lx\n", ret);

    LocalFree(oneshot_blob);
    free(enc.data);
    free(plain);
    NCryptCloseProtectionDescriptor(desc);
}

static void test_hardening_regressions(void)
{
    NCRYPT_PROV_HANDLE prov = 0;
    NCRYPT_KEY_HANDLE key = 0, key2 = 0, reopened = 0;
    NCRYPT_SECRET_HANDLE sec1 = 0, sec2 = 0;
    NCRYPT_DESCRIPTOR_HANDLE desc = NULL;
    NCRYPT_STREAM_HANDLE sh = NULL;
    NCRYPT_PROTECT_STREAM_INFO sinfo;
    NCRYPT_PROTECT_STREAM_INFO_EX sinfo_ex;
    struct stream_accum enc, dec;
    BCRYPT_KEY_DATA_BLOB_HEADER kdh;
    BYTE kblob[sizeof(BCRYPT_KEY_DATA_BLOB_HEADER) + 16];
    BYTE *protected_blob = NULL, *pub_blob = NULL;
    ULONG protected_len = 0, pub_len = 0;
    DWORD bitlen = 0, res = 0;
    WCHAR non_nul[8] = { 'C','h','a','i','n','i','n','g' };
    WCHAR non_nul_name[4] = { 't','e','s','t' };
    NCryptBuffer kbuf;
    NCryptBufferDesc kdesc;
    SECURITY_STATUS ret;

    ret = NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0);
    ok(ret == ERROR_SUCCESS, "OpenStorageProvider got %#lx\n", ret);

    /* 1. Non-NUL BCRYPT_CHAINING_MODE on NCrypt key must return NTE_INVALID_PARAMETER */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_AES_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "CreatePersistedKey AES got %#lx\n", ret);
    ret = NCryptSetProperty(key, BCRYPT_CHAINING_MODE, (BYTE *)non_nul, sizeof(non_nul), 0);
    ok(ret == NTE_INVALID_PARAMETER, "non-NUL chaining mode got %#lx\n", ret);
    NCryptFreeObject(key);

    /* 2. NCryptImportKey: 32-bit cbKeyData wrap, non-NUL key name, invalid name, NTE_EXISTS */
    kdh.dwMagic = BCRYPT_KEY_DATA_BLOB_MAGIC;
    kdh.dwVersion = BCRYPT_KEY_DATA_BLOB_VERSION1;
    kdh.cbKeyData = 0xffffffffu;
    ret = NCryptImportKey(prov, 0, BCRYPT_KEY_DATA_BLOB, NULL, &key, (BYTE *)&kdh, sizeof(kdh), 0);
    ok(ret == NTE_BAD_DATA, "cbKeyData wrap got %#lx\n", ret);

    kdh.cbKeyData = 16;
    memcpy(kblob, &kdh, sizeof(kdh));
    memset(kblob + sizeof(kdh), 0x42, 16);

    kbuf.BufferType = NCRYPTBUFFER_PKCS_KEY_NAME;
    kbuf.pvBuffer = non_nul_name;
    kbuf.cbBuffer = sizeof(non_nul_name);
    kdesc.ulVersion = NCRYPTBUFFER_VERSION;
    kdesc.cBuffers = 1;
    kdesc.pBuffers = &kbuf;
    ret = NCryptImportKey(prov, 0, BCRYPT_KEY_DATA_BLOB, &kdesc, &key, kblob, sizeof(kblob), 0);
    ok(ret == NTE_INVALID_PARAMETER, "non-NUL PKCS_KEY_NAME got %#lx\n", ret);

    kbuf.pvBuffer = (void *)L"\\\\~\\badname";
    kbuf.cbBuffer = sizeof(L"\\\\~\\badname");
    ret = NCryptImportKey(prov, 0, BCRYPT_KEY_DATA_BLOB, &kdesc, &key, kblob, sizeof(kblob), 0);
    ok(ret == NTE_INVALID_PARAMETER, "bad prefix key name got %#lx\n", ret);

    kbuf.pvBuffer = (void *)L"wine_import_dup_test";
    kbuf.cbBuffer = sizeof(L"wine_import_dup_test");
    ret = NCryptImportKey(prov, 0, BCRYPT_KEY_DATA_BLOB, &kdesc, &key, kblob, sizeof(kblob), NCRYPT_OVERWRITE_KEY_FLAG);
    ok(ret == ERROR_SUCCESS, "first import got %#lx\n", ret);
    ret = NCryptImportKey(prov, 0, BCRYPT_KEY_DATA_BLOB, &kdesc, &key2, kblob, sizeof(kblob), 0);
    ok(ret == NTE_EXISTS, "duplicate import without overwrite got %#lx\n", ret);
    ret = NCryptImportKey(prov, 0, BCRYPT_KEY_DATA_BLOB, &kdesc, &key2, kblob, sizeof(kblob), NCRYPT_OVERWRITE_KEY_FLAG);
    ok(ret == ERROR_SUCCESS, "duplicate import with overwrite got %#lx\n", ret);
    NCryptFreeObject(key);
    NCryptDeleteKey(key2, 0);

    /* 3. Persisted generic ECDH key with nistP384 curve reopens with right curve & derives secret */
    ret = NCryptCreatePersistedKey(prov, &key, BCRYPT_ECDH_ALGORITHM, L"wine_ecdh_p384_persist",
                                   0, NCRYPT_OVERWRITE_KEY_FLAG);
    ok(ret == ERROR_SUCCESS, "CreatePersistedKey generic ECDH got %#lx\n", ret);
    ret = NCryptSetProperty(key, NCRYPT_ECC_CURVE_NAME_PROPERTY, (BYTE *)BCRYPT_ECC_CURVE_SECP384R1,
                            sizeof(BCRYPT_ECC_CURVE_SECP384R1), 0);
    ok(ret == ERROR_SUCCESS, "set nistP384 curve got %#lx\n", ret);
    ret = NCryptFinalizeKey(key, 0);
    ok(ret == ERROR_SUCCESS, "Finalize generic ECDH P384 got %#lx\n", ret);
    NCryptFreeObject(key);

    ret = NCryptOpenKey(prov, &reopened, L"wine_ecdh_p384_persist", 0, 0);
    ok(ret == ERROR_SUCCESS, "OpenKey persisted generic ECDH P384 got %#lx\n", ret);
    ret = NCryptGetProperty(reopened, NCRYPT_LENGTH_PROPERTY, (BYTE *)&bitlen, sizeof(bitlen), &res, 0);
    ok(ret == ERROR_SUCCESS && bitlen == 384, "reopened ECDH P384 bitlen got %#lx, %lu\n", ret, bitlen);

    ret = NCryptCreatePersistedKey(prov, &key2, BCRYPT_ECDH_P384_ALGORITHM, NULL, 0, 0);
    ok(ret == ERROR_SUCCESS, "Create ECDH_P384 peer got %#lx\n", ret);
    ret = NCryptFinalizeKey(key2, 0);
    ok(ret == ERROR_SUCCESS, "Finalize peer got %#lx\n", ret);
    ret = NCryptExportKey(key2, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, NULL, 0, &pub_len, 0);
    ok(ret == ERROR_SUCCESS && pub_len > 0, "Export peer pub size got %#lx\n", ret);
    pub_blob = malloc(pub_len);
    ret = NCryptExportKey(key2, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, pub_blob, pub_len, &pub_len, 0);
    ok(ret == ERROR_SUCCESS, "Export peer pub got %#lx\n", ret);
    ret = NCryptImportKey(prov, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, &key, pub_blob, pub_len, 0);
    ok(ret == ERROR_SUCCESS, "Import peer pub got %#lx\n", ret);
    free(pub_blob);
    ret = NCryptSecretAgreement(reopened, key, &sec1, 0);
    ok(ret == ERROR_SUCCESS, "SecretAgreement with reopened generic ECDH P384 got %#lx\n", ret);
    NCryptFreeObject(key);
    ret = NCryptExportKey(reopened, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, NULL, 0, &pub_len, 0);
    ok(ret == ERROR_SUCCESS && pub_len > 0, "Export reopened pub size got %#lx\n", ret);
    pub_blob = malloc(pub_len);
    ret = NCryptExportKey(reopened, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, pub_blob, pub_len, &pub_len, 0);
    ok(ret == ERROR_SUCCESS, "Export reopened pub got %#lx\n", ret);
    ret = NCryptImportKey(prov, 0, BCRYPT_ECCPUBLIC_BLOB, NULL, &key, pub_blob, pub_len, 0);
    ok(ret == ERROR_SUCCESS, "Import reopened pub got %#lx\n", ret);
    free(pub_blob);
    ret = NCryptSecretAgreement(key2, key, &sec2, 0);
    ok(ret == ERROR_SUCCESS, "Peer SecretAgreement got %#lx\n", ret);
    {
        BYTE k1[32], k2[32];
        DWORD l1 = 0, l2 = 0;
        NCryptBuffer hbuf = { sizeof(BCRYPT_SHA256_ALGORITHM), KDF_HASH_ALGORITHM, (void *)BCRYPT_SHA256_ALGORITHM };
        NCryptBufferDesc hdesc = { NCRYPTBUFFER_VERSION, 1, &hbuf };
        ret = NCryptDeriveKey(sec1, BCRYPT_KDF_HASH, &hdesc, k1, sizeof(k1), &l1, 0);
        ok(ret == ERROR_SUCCESS && l1 == 32, "DeriveKey sec1 got %#lx\n", ret);
        ret = NCryptDeriveKey(sec2, BCRYPT_KDF_HASH, &hdesc, k2, sizeof(k2), &l2, 0);
        ok(ret == ERROR_SUCCESS && l2 == 32, "DeriveKey sec2 got %#lx\n", ret);
        ok(!memcmp(k1, k2, 32), "reopened ECDH P384 derived key mismatch\n");
    }
    NCryptFreeObject(sec1);
    NCryptFreeObject(sec2);
    NCryptFreeObject(key);
    NCryptFreeObject(key2);
    NCryptDeleteKey(reopened, 0);
    NCryptFreeObject(prov);

    /* 4. NCryptProtectSecret 32-bit cbData wrap check */
    ret = NCryptCreateProtectionDescriptor(L"LOCAL=user", 0, &desc);
    ok(ret == ERROR_SUCCESS, "CreateProtectionDescriptor got %#lx\n", ret);
    ret = NCryptProtectSecret(desc, 0, kblob, 0xfffffff8u, NULL, NULL, &protected_blob, &protected_len);
    ok(ret == NTE_INVALID_PARAMETER, "ProtectSecret cbData wrap got %#lx\n", ret);

    /* 5. NCryptQueryProtectionDescriptorName with odd-byte REG_SZ value must not overflow buffer */
    {
        HMODULE adv = LoadLibraryA("advapi32.dll");
        if (adv)
        {
            LSTATUS (WINAPI *pRegCreateKeyExW)(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, REGSAM,
                                               const LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
            LSTATUS (WINAPI *pRegSetValueExW)(HKEY, LPCWSTR, DWORD, DWORD, const BYTE *, DWORD);
            LSTATUS (WINAPI *pRegDeleteValueW)(HKEY, LPCWSTR);
            LSTATUS (WINAPI *pRegCloseKey)(HKEY);
            HKEY hkey = NULL;

            pRegCreateKeyExW = (void *)GetProcAddress(adv, "RegCreateKeyExW");
            pRegSetValueExW = (void *)GetProcAddress(adv, "RegSetValueExW");
            pRegDeleteValueW = (void *)GetProcAddress(adv, "RegDeleteValueW");
            pRegCloseKey = (void *)GetProcAddress(adv, "RegCloseKey");
            if (pRegCreateKeyExW && pRegSetValueExW && pRegDeleteValueW && pRegCloseKey &&
                pRegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Cryptography\\NProtect\\NamedDescriptors",
                                 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL) == ERROR_SUCCESS)
            {
                static const BYTE odd_val[21] = {
                    'L',0,'O',0,'C',0,'A',0,'L',0,'=',0,'u',0,'s',0,'e',0,'r',0, 'X'
                };
                WCHAR qbuf[16];
                SIZE_T qlen = 0;

                pRegSetValueExW(hkey, L"WineOddByteTest", 0, REG_SZ, odd_val, sizeof(odd_val));
                ret = NCryptQueryProtectionDescriptorName(L"WineOddByteTest", NULL, &qlen, 0);
                ok(ret == ERROR_SUCCESS && qlen == 11, "odd-byte query size got %#lx, %Iu\n", ret, qlen);
                memset(qbuf, 0xaa, sizeof(qbuf));
                ret = NCryptQueryProtectionDescriptorName(L"WineOddByteTest", qbuf, &qlen, 0);
                ok(ret == ERROR_SUCCESS && qlen == 11 && !wcscmp(qbuf, L"LOCAL=user") && qbuf[11] == 0xaaaa,
                   "odd-byte query value got %#lx, %Iu, canary=%#x\n", ret, qlen, qbuf[11]);
                pRegDeleteValueW(hkey, L"WineOddByteTest");
                pRegCloseKey(hkey);
            }
            FreeLibrary(adv);
        }
    }

    /* 6. DPAPI-NG streaming ASN.1 state-machine regressions */
    {
        static const BYTE sample[32] = "0123456789abcdef0123456789ABCDEF";
        SIZE_T hdr_len = 0, i;

        /* Generate an indefinite-outer streamed blob of 32 bytes (48 bytes ct+tag) */
        memset(&enc, 0, sizeof(enc));
        sinfo.pfnStreamOutput = stream_cb;
        sinfo.pvCallbackCtxt = &enc;
        ret = NCryptStreamOpenToProtect(desc, 0, NULL, &sinfo, &sh);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
        hdr_len = enc.len; /* ends with A0 80 */
        ret = NCryptStreamUpdate(sh, sample, sizeof(sample), TRUE);
        ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
        NCryptStreamClose(sh);

        /* Verify layout: hdr ends with A0 80, followed by 04 30 <48B> + 10 zero bytes */
        ok(hdr_len >= 2 && enc.data[hdr_len - 2] == 0xa0 && enc.data[hdr_len - 1] == 0x80 &&
           enc.len == hdr_len + 2 + 48 + 10 && enc.data[hdr_len] == 0x04 && enc.data[hdr_len + 1] == 48,
           "unexpected streamed layout (hdr=%Iu, total=%Iu)\n", hdr_len, enc.len);

        if (hdr_len >= 2 && enc.len == hdr_len + 2 + 48 + 10)
        {
            const BYTE *ct48 = enc.data + hdr_len + 2;
            BYTE *blob_prim_indef, *blob_cons_def, *blob_bad_short;
            SIZE_T len_prim_indef, len_cons_def, len_bad_short;

            /* 6a. Primitive definite 0x80 inside 4 indefinite outer containers (+ 8 EOC bytes) */
            len_prim_indef = (hdr_len - 2) + 2 + 48 + 8;
            blob_prim_indef = malloc(len_prim_indef);
            memcpy(blob_prim_indef, enc.data, hdr_len - 2);
            blob_prim_indef[hdr_len - 2] = 0x80;
            blob_prim_indef[hdr_len - 1] = 48;
            memcpy(blob_prim_indef + hdr_len, ct48, 48);
            memset(blob_prim_indef + hdr_len + 48, 0, 8);

            /* Feed in one call */
            memset(&dec, 0, sizeof(dec));
            sinfo.pfnStreamOutput = stream_cb;
            sinfo.pvCallbackCtxt = &dec;
            ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
            ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
            ret = NCryptStreamUpdate(sh, blob_prim_indef, len_prim_indef, TRUE);
            ok(ret == ERROR_SUCCESS && dec.saw_final && dec.len == sizeof(sample) &&
               !memcmp(dec.data, sample, sizeof(sample)),
               "prim 0x80 + outer EOCs single-call got %#lx (len=%Iu)\n", ret, dec.len);
            NCryptStreamClose(sh);
            free(dec.data);

            /* Feed split: header+payload first, then outer EOCs 1 byte at a time */
            memset(&dec, 0, sizeof(dec));
            ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
            ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
            ret = NCryptStreamUpdate(sh, blob_prim_indef, hdr_len + 48, FALSE);
            ok(ret == ERROR_SUCCESS, "prim 0x80 payload part got %#lx\n", ret);
            for (i = 0; i < 8; i++)
            {
                ret = NCryptStreamUpdate(sh, blob_prim_indef + hdr_len + 48 + i, 1, i == 7);
                ok(ret == ERROR_SUCCESS, "prim 0x80 EOC byte %Iu got %#lx\n", i, ret);
            }
            ok(dec.saw_final && dec.len == sizeof(sample) && !memcmp(dec.data, sample, sizeof(sample)),
               "prim 0x80 + outer EOCs split mismatch (len=%Iu)\n", dec.len);
            NCryptStreamClose(sh);
            free(dec.data);
            free(blob_prim_indef);

            /* 6b. Definite constructed 0xA0 (two 04 18 chunks) inside 4 indefinite outer containers */
            len_cons_def = (hdr_len - 2) + 2 + (2 + 24) + (2 + 24) + 8;
            blob_cons_def = malloc(len_cons_def);
            memcpy(blob_cons_def, enc.data, hdr_len - 2);
            blob_cons_def[hdr_len - 2] = 0xa0;
            blob_cons_def[hdr_len - 1] = 52;
            blob_cons_def[hdr_len] = 0x04;
            blob_cons_def[hdr_len + 1] = 24;
            memcpy(blob_cons_def + hdr_len + 2, ct48, 24);
            blob_cons_def[hdr_len + 26] = 0x04;
            blob_cons_def[hdr_len + 27] = 24;
            memcpy(blob_cons_def + hdr_len + 28, ct48 + 24, 24);
            memset(blob_cons_def + hdr_len + 52, 0, 8);

            memset(&dec, 0, sizeof(dec));
            ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
            ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
            for (i = 0; i < len_cons_def; i++)
            {
                ret = NCryptStreamUpdate(sh, blob_cons_def + i, 1, i + 1 == len_cons_def);
                ok(ret == ERROR_SUCCESS, "cons def 0xA0 byte %Iu got %#lx\n", i, ret);
                if (ret != ERROR_SUCCESS) break;
            }
            ok(dec.saw_final && dec.len == sizeof(sample) && !memcmp(dec.data, sample, sizeof(sample)),
               "cons def 0xA0 mismatch (len=%Iu)\n", dec.len);
            NCryptStreamClose(sh);
            free(dec.data);

            /* 6c. Malformed short-form 0x04 chunk exceeding constructed_def_left -> NTE_BAD_DATA */
            len_bad_short = len_cons_def;
            blob_bad_short = malloc(len_bad_short);
            memcpy(blob_bad_short, blob_cons_def, len_bad_short);
            blob_bad_short[hdr_len + 1] = 60; /* > remaining 50 bytes */
            memset(&dec, 0, sizeof(dec));
            ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
            ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
            ret = NCryptStreamUpdate(sh, blob_bad_short, len_bad_short, TRUE);
            ok(ret == NTE_BAD_DATA, "bad short-form chunk length got %#lx\n", ret);
            /* Subsequent Update on failed stream must fail cleanly without leaking */
            ret = NCryptStreamUpdate(sh, blob_bad_short, 4, TRUE);
            ok(ret == NTE_INVALID_HANDLE, "post-error Update got %#lx\n", ret);
            NCryptStreamClose(sh);
            free(dec.data);
            free(blob_bad_short);
            free(blob_cons_def);
        }

        /* 6d. Definite constructed 0xA0 with 0 outer EOCs (no trailing bytes before fFinal) */
        ret = NCryptProtectSecret(desc, 0, sample, sizeof(sample), NULL, NULL, &protected_blob, &protected_len);
        ok(ret == ERROR_SUCCESS && protected_len > 50, "ProtectSecret got %#lx\n", ret);
        if (ret == ERROR_SUCCESS && protected_len > 50 &&
            protected_blob[protected_len - 50] == 0x80 && protected_blob[protected_len - 49] == 48)
        {
            /* Rewrite 4 outer definite DER lengths (+4 bytes) and replace 80 30 <48B> with A0 34 04 18 <24B> 04 18 <24B> */
            BYTE *def_a0 = malloc(protected_len + 4);
            const BYTE *ct48 = protected_blob + protected_len - 48;
            SIZE_T pos = 0, out_pos = 0;
            BOOL ok_patch = TRUE;

            memcpy(def_a0, protected_blob, protected_len - 50);
            /* Walk the 4 nested definite containers: 30 (ContentInfo), A0, 30 (EnvelopedData), 30 (EncryptedContentInfo) */
            for (i = 0; i < 4 && ok_patch; i++)
            {
                BYTE lb;
                if (i == 1)
                {
                    /* skip OID inside ContentInfo: 06 <len> <val> */
                    pos += 2 + def_a0[pos + 1];
                }
                else if (i == 3)
                {
                    /* inside EnvelopedData: skip version (02 01 02) and recipientInfos (31 ...) */
                    pos += 3;
                    if (def_a0[pos] == 0x31)
                    {
                        BYTE rlb = def_a0[pos + 1];
                        if ((rlb & 0x80) == 0) pos += 2 + rlb;
                        else if (rlb == 0x81) pos += 3 + def_a0[pos + 2];
                        else if (rlb == 0x82) pos += 4 + ((SIZE_T)def_a0[pos + 2] << 8) + def_a0[pos + 3];
                        else ok_patch = FALSE;
                    }
                    else ok_patch = FALSE;
                }
                if (!ok_patch) break;
                lb = def_a0[pos + 1];
                if ((lb & 0x80) == 0)
                {
                    if (lb + 4 <= 0x7f) def_a0[pos + 1] = (BYTE)(lb + 4);
                    else ok_patch = FALSE;
                    pos += 2;
                }
                else if (lb == 0x81)
                {
                    if (def_a0[pos + 2] + 4 <= 0xff) def_a0[pos + 2] = (BYTE)(def_a0[pos + 2] + 4);
                    else ok_patch = FALSE;
                    pos += 3;
                }
                else if (lb == 0x82)
                {
                    ULONG v = ((ULONG)def_a0[pos + 2] << 8) + def_a0[pos + 3] + 4;
                    def_a0[pos + 2] = (BYTE)(v >> 8);
                    def_a0[pos + 3] = (BYTE)(v & 0xff);
                    pos += 4;
                }
                else ok_patch = FALSE;
            }
            if (ok_patch)
            {
                out_pos = protected_len - 50;
                def_a0[out_pos++] = 0xa0;
                def_a0[out_pos++] = 52;
                def_a0[out_pos++] = 0x04;
                def_a0[out_pos++] = 24;
                memcpy(def_a0 + out_pos, ct48, 24);
                out_pos += 24;
                def_a0[out_pos++] = 0x04;
                def_a0[out_pos++] = 24;
                memcpy(def_a0 + out_pos, ct48 + 24, 24);
                out_pos += 24;

                memset(&dec, 0, sizeof(dec));
                sinfo.pfnStreamOutput = stream_cb;
                sinfo.pvCallbackCtxt = &dec;
                ret = NCryptStreamOpenToUnprotect(&sinfo, 0, NULL, &sh);
                ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
                ret = NCryptStreamUpdate(sh, def_a0, out_pos, TRUE);
                ok(ret == ERROR_SUCCESS && dec.saw_final && dec.len == sizeof(sample) &&
                   !memcmp(dec.data, sample, sizeof(sample)),
                   "cons def 0xA0 (0 outer EOCs) got %#lx (len=%Iu)\n", ret, dec.len);
                NCryptStreamClose(sh);
                free(dec.data);
            }
            free(def_a0);
        }

        /* 6e. UNP_HEADER error cleanup via failing Ex callback + subsequent Update */
        if (protected_blob)
        {
            memset(&dec, 0, sizeof(dec));
            dec.force_error = E_ABORT;
            sinfo_ex.pfnStreamOutputEx = stream_cb_ex;
            sinfo_ex.pvCallbackCtxt = &dec;
            ret = NCryptStreamOpenToUnprotectEx(&sinfo_ex, 0, NULL, &sh);
            ok(ret == ERROR_SUCCESS, "got %#lx\n", ret);
            ret = NCryptStreamUpdate(sh, protected_blob, protected_len, FALSE);
            ok(ret == E_ABORT, "failing Ex header cb got %#lx\n", ret);
            dec.force_error = ERROR_SUCCESS;
            ret = NCryptStreamUpdate(sh, protected_blob, protected_len, TRUE);
            ok(ret == NTE_INVALID_HANDLE, "Update after UNP_HEADER failure got %#lx\n", ret);
            ret = NCryptStreamClose(sh);
            ok(ret == ERROR_SUCCESS, "Close after UNP_HEADER failure got %#lx\n", ret);
            free(dec.data);
            LocalFree(protected_blob);
        }

        free(enc.data);
    }

    NCryptCloseProtectionDescriptor(desc);
}

START_TEST(ncrypt)
{
    test_key_import_rsa();
    test_free_object();
    test_get_property();
    test_set_property();
    test_create_persisted_key();
    test_finalize_key();
    test_verify_signature();
    test_NCryptIsAlgSupported();
    test_NCryptEncrypt();
    test_NCryptDecrypt();
    test_NCryptExportKey();
    test_NCryptImportKey();
    test_provider_and_custom_properties();
    test_symmetric_and_persisted_keys();
    test_rsa_pkcs1_verify_extended();
    test_enum_providers_and_algorithms();
    test_secret_agreement_and_derive_key();
    test_key_derivation_all_kdfs();
    test_dpapi_ng_descriptors();
    test_dpapi_ng_oneshot();
    test_dpapi_ng_streaming();
    test_hardening_regressions();
}
