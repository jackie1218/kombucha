/*
 * Copyright 2021 Paul Gofman for CodeWeavers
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
 *
 */

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "gamingtcui.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(gamingtcui);

HRESULT WINAPI ProcessPendingGameUI(BOOL wait_for_completion)
{
    FIXME("wait_for_completion %#x stub.\n", wait_for_completion);

    return S_OK;
}

HRESULT WINAPI ShowPlayerPickerUI(HSTRING prompt_display_text, const HSTRING *xuids, size_t xuid_count,
        const HSTRING *preselected_xuids, size_t preselected_xuid_count, size_t min_selection_count,
        size_t max_selection_count, PlayerPickerUICompletionRoutine completion_routine, void *context)
{
    FIXME("prompt_display_text %p, xuids %p, xuid_count %Iu, preselected_xuids %p, preselected_xuid_count %Iu,"
            " min_selection_count %Iu, max_selection_count %Iu, completion_routine %p, context %p semi-stub.\n",
            prompt_display_text, xuids, xuid_count, preselected_xuids, preselected_xuid_count,
            min_selection_count, max_selection_count, completion_routine, context);

    if (completion_routine)
        completion_routine(S_OK, context, preselected_xuids, preselected_xuid_count);

    return S_OK;
}

HRESULT WINAPI ShowProfileCardUI(HSTRING target_user_xuid, GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("target_user_xuid %p, completion_routine %p, context %p stub.\n",
            target_user_xuid, completion_routine, context);

    if (completion_routine)
        completion_routine(S_OK, context);

    return S_OK;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_OK;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, void **factory)
{
    FIXME("classid %p, factory %p stub.\n", classid, factory);
    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub.\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI CheckGamingPrivilegeSilently(UINT32 privilege_id, HSTRING scope, HSTRING policy, BOOL *has_privilege)
{
    FIXME("privilege_id %u, scope %p, policy %p, has_privilege %p stub.\n", privilege_id, scope, policy, has_privilege);
    if (!has_privilege) return E_INVALIDARG;
    *has_privilege = TRUE;
    return S_OK;
}

HRESULT WINAPI CheckGamingPrivilegeSilentlyForUser(void *user, UINT32 privilege_id, HSTRING scope,
        HSTRING policy, BOOL *has_privilege)
{
    return CheckGamingPrivilegeSilently(privilege_id, scope, policy, has_privilege);
}

HRESULT WINAPI CheckGamingPrivilegeWithUI(UINT32 privilege_id, HSTRING scope, HSTRING policy,
        HSTRING friendly_message, GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("privilege_id %u, scope %p, policy %p, friendly_message %p, completion_routine %p, context %p stub.\n",
            privilege_id, scope, policy, friendly_message, completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI CheckGamingPrivilegeWithUIForUser(void *user, UINT32 privilege_id, HSTRING scope,
        HSTRING policy, HSTRING friendly_message, GameUICompletionRoutine completion_routine, void *context)
{
    return CheckGamingPrivilegeWithUI(privilege_id, scope, policy, friendly_message, completion_routine, context);
}

HRESULT WINAPI ShowChangeFriendRelationshipUI(HSTRING target_user_xuid, GameUICompletionRoutine completion_routine,
        void *context)
{
    FIXME("target_user_xuid %p, completion_routine %p, context %p stub.\n", target_user_xuid, completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowChangeFriendRelationshipUIForUser(void *user, HSTRING target_user_xuid,
        GameUICompletionRoutine completion_routine, void *context)
{
    return ShowChangeFriendRelationshipUI(target_user_xuid, completion_routine, context);
}

HRESULT WINAPI ShowCustomizeUserProfileUI(GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("completion_routine %p, context %p stub.\n", completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowCustomizeUserProfileUIForUser(void *user, GameUICompletionRoutine completion_routine,
        void *context)
{
    return ShowCustomizeUserProfileUI(completion_routine, context);
}

HRESULT WINAPI ShowFindFriendsUI(GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("completion_routine %p, context %p stub.\n", completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowFindFriendsUIForUser(void *user, GameUICompletionRoutine completion_routine, void *context)
{
    return ShowFindFriendsUI(completion_routine, context);
}

HRESULT WINAPI ShowGameInfoUI(UINT32 title_id, GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("title_id %#x, completion_routine %p, context %p stub.\n", title_id, completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowGameInfoUIForUser(void *user, UINT32 title_id,
        GameUICompletionRoutine completion_routine, void *context)
{
    return ShowGameInfoUI(title_id, completion_routine, context);
}

HRESULT WINAPI ShowGameInviteUI(HSTRING service_config_id, HSTRING session_template_name, HSTRING session_id,
        HSTRING invitation_display_text, GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("service_config_id %p, session_template_name %p, session_id %p, text %p, routine %p, ctx %p stub.\n",
            service_config_id, session_template_name, session_id, invitation_display_text, completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowGameInviteUIForUser(void *user, HSTRING service_config_id, HSTRING session_template_name,
        HSTRING session_id, HSTRING invitation_display_text, GameUICompletionRoutine completion_routine, void *context)
{
    return ShowGameInviteUI(service_config_id, session_template_name, session_id,
            invitation_display_text, completion_routine, context);
}

HRESULT WINAPI ShowGameInviteUIWithContext(HSTRING service_config_id, HSTRING session_template_name,
        HSTRING session_id, HSTRING invitation_display_text, HSTRING custom_activation_context,
        GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("service_config_id %p, session_template_name %p, session_id %p, text %p, custom %p, routine %p, ctx %p stub.\n",
            service_config_id, session_template_name, session_id, invitation_display_text,
            custom_activation_context, completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowGameInviteUIWithContextForUser(void *user, HSTRING service_config_id,
        HSTRING session_template_name, HSTRING session_id, HSTRING invitation_display_text,
        HSTRING custom_activation_context, GameUICompletionRoutine completion_routine, void *context)
{
    return ShowGameInviteUIWithContext(service_config_id, session_template_name, session_id,
            invitation_display_text, custom_activation_context, completion_routine, context);
}

HRESULT WINAPI ShowPlayerPickerUIForUser(void *user, HSTRING prompt_display_text, const HSTRING *xuids,
        SIZE_T xuid_count, const HSTRING *preselected_xuids, SIZE_T preselected_xuid_count,
        SIZE_T min_selection_count, SIZE_T max_selection_count,
        PlayerPickerUICompletionRoutine completion_routine, void *context)
{
    return ShowPlayerPickerUI(prompt_display_text, xuids, xuid_count, preselected_xuids,
            preselected_xuid_count, min_selection_count, max_selection_count, completion_routine, context);
}

HRESULT WINAPI ShowProfileCardUIForUser(void *user, HSTRING target_user_xuid,
        GameUICompletionRoutine completion_routine, void *context)
{
    return ShowProfileCardUI(target_user_xuid, completion_routine, context);
}

HRESULT WINAPI ShowTitleAchievementsUI(UINT32 title_id, GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("title_id %#x, completion_routine %p, context %p stub.\n", title_id, completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowTitleAchievementsUIForUser(void *user, UINT32 title_id,
        GameUICompletionRoutine completion_routine, void *context)
{
    return ShowTitleAchievementsUI(title_id, completion_routine, context);
}

HRESULT WINAPI ShowUserSettingsUI(GameUICompletionRoutine completion_routine, void *context)
{
    FIXME("completion_routine %p, context %p stub.\n", completion_routine, context);
    if (completion_routine) completion_routine(S_OK, context);
    return S_OK;
}

HRESULT WINAPI ShowUserSettingsUIForUser(void *user, GameUICompletionRoutine completion_routine, void *context)
{
    return ShowUserSettingsUI(completion_routine, context);
}

HRESULT WINAPI TryCancelPendingGameUI(void)
{
    FIXME("() stub.\n");
    return S_OK;
}
