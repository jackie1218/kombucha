/*
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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

#ifndef __BCP47LANGS_H__
#define __BCP47LANGS_H__

#include <windef.h>
#include <winstring.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum BCP47_DIRECTIONALITY
{
    BCP47_DIRECTIONALITY_INVALID = -1,
    BCP47_DIRECTIONALITY_LTR     = 0,
    BCP47_DIRECTIONALITY_RTL     = 1,
    BCP47_DIRECTIONALITY_TTB_LTR = 2,
    BCP47_DIRECTIONALITY_TTB_RTL = 3,
} BCP47_DIRECTIONALITY;

HRESULT WINAPI AppendUserLanguageInputMethods(PCWSTR tag, WCHAR delimiter, PCWSTR input_methods);
HRESULT WINAPI AppendUserLanguageInternal(LCID lcid);
HRESULT WINAPI AppendUserLanguages(WCHAR delimiter, PCWSTR language_list);
HRESULT WINAPI Bcp47BufferFromLcid(LCID lcid, PWSTR buffer, ULONG buffer_length);
HRESULT WINAPI Bcp47FindClosestLanguage(HSTRING candidate_list, HSTRING target_tag, INT min_similarity, HSTRING *closest_tag);
HRESULT WINAPI Bcp47FromCompactTagInternal(UINT64 compact_tag, HSTRING *bcp47_tag);
HRESULT WINAPI Bcp47FromHkl(HKL hkl, HSTRING *bcp47_tag);
HRESULT WINAPI Bcp47FromLcid(LCID lcid, HSTRING *bcp47_tag);
HRESULT WINAPI Bcp47GetAbbreviation(HSTRING bcp47_tag, HSTRING *abbreviation);
HRESULT WINAPI Bcp47GetDirectionality(HSTRING bcp47_tag, INT *directionality);
HRESULT WINAPI Bcp47GetDistance(HSTRING tag1, HSTRING tag2, INT *distance);
HRESULT WINAPI Bcp47GetExtensionSingletons(HSTRING bcp47_tag, HSTRING *singletons);
HRESULT WINAPI Bcp47GetExtensionSubstring(HSTRING bcp47_tag, WCHAR singleton, HSTRING *substring);
HRESULT WINAPI Bcp47GetIsoLanguageCode(HSTRING bcp47_tag, HSTRING *language_code);
HRESULT WINAPI Bcp47GetIsoScriptCode(HSTRING bcp47_tag, HSTRING *script_code);
HRESULT WINAPI Bcp47GetLanguageName(HSTRING bcp47_tag, HSTRING *display_name);
HRESULT WINAPI Bcp47GetMuiForm(HSTRING bcp47_tag, HSTRING *mui_tag);
HRESULT WINAPI Bcp47GetNeutralForm(HSTRING bcp47_tag, HSTRING *neutral_tag);
HRESULT WINAPI Bcp47GetNlsForm(HSTRING bcp47_tag, HSTRING *nls_tag);
HRESULT WINAPI Bcp47GetSubtagMapInternal(HSTRING bcp47_tag, UINT32 *subtag_mask);
HRESULT WINAPI Bcp47GetUnIsoRegionCode(HSTRING bcp47_tag, HSTRING *region_code);
HRESULT WINAPI Bcp47IsWellFormed(HSTRING bcp47_tag, BOOL *is_well_formed);
HRESULT WINAPI Bcp47Normalize(HSTRING bcp47_tag, HSTRING *normalized_tag);
HRESULT WINAPI ClearApplicationLanguageOverride(PCWSTR package_family_name);
HRESULT WINAPI ClearApplicationManifestLanguages(PCWSTR package_family_name);
HRESULT WINAPI ClearHttpAcceptLanguageOptOut(void);
HRESULT WINAPI ClearUserDisplayLanguageOverride(void);
HRESULT WINAPI ClearUserLocaleFromLanguageProfileOptOut(void);
HRESULT WINAPI CompactTagFromBcp47Internal(HSTRING bcp47_tag, UINT64 *compact_tag);
HRESULT WINAPI GetApplicationLanguageOverride(PCWSTR package_family_name, HSTRING *override_tag);
HRESULT WINAPI GetApplicationLanguages(PCWSTR package_family_name, WCHAR delimiter, HSTRING *languages);
HRESULT WINAPI GetApplicationManifestLanguages(PCWSTR package_family_name, WCHAR delimiter, HSTRING *languages);
HRESULT WINAPI GetAppropriateUserLocaleForUserLanguages(HSTRING *locale_name);
HRESULT WINAPI GetAppropriateUserPreferredAndDisplayLanguagesForUser(PSID user_sid, WCHAR delimiter, HSTRING *languages);
HRESULT WINAPI GetClosestMatchingUserLanguage(PCWSTR target_tag, INT min_similarity, PWSTR closest_tag);
HRESULT WINAPI GetDisplayLanguagesForAllUsers(WCHAR delimiter, HSTRING *languages, SIZE_T *count);
HRESULT WINAPI GetFontFallbackLanguageList(PCWSTR bcp47_tag, SIZE_T buffer_length, PWSTR buffer, SIZE_T *required_length);
HRESULT WINAPI GetHttpAcceptLanguageOptOut(BOOLEAN *opt_out);
HRESULT WINAPI GetInputMethodOverrideForUser(PSID user_sid, HSTRING *input_method);
HRESULT WINAPI GetPendingUserDisplayLanguage(HSTRING *language);
HRESULT WINAPI GetRelevantLocalesFromLanguageTags(PCWSTR language_list, WCHAR delimiter, BOOL include_unsupported, PWSTR *locales);
HRESULT WINAPI GetSerializedUserLanguageProfile(HSTRING *serialized_profile);
HRESULT WINAPI GetSerializedUserLanguagesForUser(PSID user_sid, WCHAR delimiter, HSTRING *languages);
HRESULT WINAPI GetStartingUserDisplayLanguage(HSTRING *language);
HRESULT WINAPI GetUserDisplayLanguageOverride(HSTRING *language);
HRESULT WINAPI GetUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, HSTRING *input_methods);
HRESULT WINAPI GetUserLanguageInputMethodsForUser(PSID user_sid, PCWSTR bcp47_tag, WCHAR delimiter, HSTRING *input_methods);
HRESULT WINAPI GetUserLanguages(WCHAR delimiter, HSTRING *languages);
HRESULT WINAPI GetUserLanguagesForAllUsers(WCHAR delimiter, HSTRING *languages, SIZE_T *count, BOOLEAN include_display_languages);
HRESULT WINAPI GetUserLanguagesForUser(PSID user_sid, WCHAR delimiter, HSTRING *languages);
HRESULT WINAPI GetUserLocaleFromLanguageProfileOptOut(BOOLEAN *opt_out);
HRESULT WINAPI IsTransientLcid(LCID lcid, BOOL *is_transient);
HRESULT WINAPI LanguageListAsMuiForm(WCHAR in_delimiter, HSTRING in_list, WCHAR out_delimiter, HSTRING *out_list);
HRESULT WINAPI LcidFromBcp47(HSTRING bcp47_tag, LCID *lcid);
HRESULT WINAPI RemoveInputsForAllLanguagesInternal(void);
HRESULT WINAPI RemoveUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, PCWSTR input_methods);
HRESULT WINAPI ResolveLanguages(WCHAR cand_delim, PCWSTR candidate_list, WCHAR pref_delim, PCWSTR preferred_list, WCHAR out_delim, HSTRING *resolved_list);
HRESULT WINAPI SetApplicationLanguageOverride(PCWSTR package_family_name, PCWSTR override_tag);
HRESULT WINAPI SetApplicationManifestLanguages(PCWSTR package_family_name, WCHAR delimiter, PCWSTR language_list);
HRESULT WINAPI SetHttpAcceptLanguageOptOut(void);
HRESULT WINAPI SetInputMethodOverride(PCWSTR input_method);
HRESULT WINAPI SetPreviousUserDisplayLanguages(void);
HRESULT WINAPI SetStartingUserDisplayLanguage(PCWSTR language_tag);
HRESULT WINAPI SetUserDisplayLanguageOverride(PCWSTR language_tag);
HRESULT WINAPI SetUserLanguageInputMethods(PCWSTR bcp47_tag, WCHAR delimiter, PCWSTR input_methods);
HRESULT WINAPI SetUserLanguagesInternal(WCHAR delimiter, PCWSTR language_list);
HRESULT WINAPI SetUserLanguagesInternalCore(WCHAR delimiter, PCWSTR language_list, BOOL skip_speller_sync);
HRESULT WINAPI SetUserLocaleFromLanguageProfileOptOut(void);

#ifdef __cplusplus
}
#endif

#endif /* __BCP47LANGS_H__ */
