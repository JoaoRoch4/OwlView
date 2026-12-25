# Android 37's permissions (370)

Made by `scripts/android37.py permissions-list` from https://developer.android.com/reference/android/Manifest.permission (Android Open Source Project, Apache 2.0). One in full: `android37.py perm NAME`.

- **New in 37, 37.1 and 37.2:** `ACCESS_BIOMETRIC_SENSOR_STRENGTHS` (37, unknown), `ACCESS_HID` (37.1, special), `ACCESS_LOCAL_NETWORK` (37, runtime), `BIND_ALTERNATIVE_MESSAGE_TRANSPORT_SERVICE` (37, unknown), `BIND_CONTENT_RESTRICTION_SERVICE` (37.2, system), `BIND_CONTENT_SAFETY_SERVICE` (37.2, system), `BIND_DATA_MIGRATION_FOR_PRIVATECOMPUTE` (37, system), `BIND_PCC_EGRESS_SERVICE` (37.2, system), `INSTALL_PACKAGES_AS_REGISTERED_APP_STORE` (37.2, system), `LOCK_APPS` (37.2, system), `MANAGE_ASSISTANT_AUDIO` (37.2, special), `MANAGE_CONTACTS` (37.2, special), `MANAGE_DEVICE_POLICY_UNIVERSAL_CLIPBOARD` (37.2, system), `MANAGE_PERIPHERAL_CUSTOMIZATION` (37.1, special), `OVERRIDE_MEDIA_SESSION_OWNER` (37, unknown), `PROVIDE_PRIVATE_COMPUTE_SERVICES` (37, system), `QUERY_APP_USAGE` (37.2, system), `READ_ASSIST_STRUCTURE_SCREEN_CONTENT` (37, install), `READ_HOME_TIME_ZONE` (37.2, system), `READ_UPDATE_ENGINE_LOGS` (37.2, unknown), `REPOSITION_SELF_WINDOWS` (37, system), `REQUEST_COMPANION_PROFILE_MEDICAL` (37, unknown), `SHOW_POWER_MENU` (37, unknown), `SHOW_POWER_MENU_PRIVILEGED` (37, unknown), `USE_LOCATION_BUTTON` (37, install), `USE_PINNED_WINDOWING_LAYER` (37, install)

## Runtime: declare and ask (the system's dialog) (43)

| Permission | API | What for |
|---|---|---|
| `ACCEPT_HANDOVER` | 28 | Allows a calling app to continue a call which was started in another app. |
| `ACCESS_BACKGROUND_LOCATION` | 29 | Allows an app to access location in the background. |
| `ACCESS_COARSE_LOCATION` | 1 | Allows an app to access approximate location. |
| `ACCESS_FINE_LOCATION` | 1 | Allows an app to access precise location. |
| `ACCESS_LOCAL_NETWORK` | 37 | Required to be able to advertise and connect to local network devices. |
| `ACCESS_MEDIA_LOCATION` | 29 | Allows an application to access any geographic locations persisted in the user's shared collection. |
| `ACTIVITY_RECOGNITION` | 29 | Allows an application to recognize physical activity. |
| `ADD_VOICEMAIL` | 14 | Allows an application to add voicemails into the system. |
| `ANSWER_PHONE_CALLS` | 26 | Allows the app to answer an incoming phone call. |
| `BLUETOOTH_ADVERTISE` | 31 | Required to be able to advertise to nearby Bluetooth devices. |
| `BLUETOOTH_CONNECT` | 31 | Required to be able to connect to paired Bluetooth devices. |
| `BLUETOOTH_SCAN` | 31 | Required to be able to discover and pair nearby Bluetooth devices. |
| `BODY_SENSORS` | 20 | Allows an application to access data from sensors that the user uses to measure what is happening inside their body, such as heart rate. |
| `BODY_SENSORS_BACKGROUND` | 33 | Allows an application to access data from sensors that the user uses to measure what is happening inside their body, such as heart rate. |
| `CALL_PHONE` | 1 | Allows an application to initiate a phone call without going through the Dialer user interface for the user to confirm the call. |
| `CAMERA` | 1 | Required to be able to access the camera device. |
| `GET_ACCOUNTS` | 1 | Allows access to the list of accounts in the Accounts Service. |
| `NEARBY_WIFI_DEVICES` | 33 | Required to be able to advertise and connect to nearby devices via Wi-Fi. |
| `POST_NOTIFICATIONS` | 33 | Allows an app to post notifications |
| `PROCESS_OUTGOING_CALLS` (deprecated) | 1 | This constant was deprecated in API level 29. Applications should use `CallRedirectionService` instead of the `Intent.ACTION_NEW_OUTGOING_CALL` broadcast. |
| `RANGING` | 36 | Required to be able to range to devices using generic ranging module. |
| `READ_CALENDAR` | 1 | Allows an application to read the user's calendar data. |
| `READ_CALL_LOG` | 16 | Allows an application to read the user's call log. |
| `READ_CONTACTS` | 1 | Allows an application to read the user's contacts data. |
| `READ_EXTERNAL_STORAGE` | 16 | Allows an application to read from external storage. |
| `READ_MEDIA_AUDIO` | 33 | Allows an application to read audio files from external storage. |
| `READ_MEDIA_IMAGES` | 33 | Allows an application to read image files from external storage. |
| `READ_MEDIA_VIDEO` | 33 | Allows an application to read video files from external storage. |
| `READ_MEDIA_VISUAL_USER_SELECTED` | 34 | Allows an application to read image or video files from external storage that a user has selected via the permission prompt photo picker. |
| `READ_PHONE_NUMBERS` | 26 | Allows read access to the device's phone number(s), which is exposed to instant applications. |
| `READ_PHONE_STATE` | 1 | Allows read only access to phone state, including the current cellular network information, the status of any ongoing calls, and a list of any `PhoneAccount`s register… |
| `READ_SMS` | 1 | Allows an application to read SMS messages. |
| `RECEIVE_MMS` | 1 | Allows an application to monitor incoming MMS messages. |
| `RECEIVE_SMS` | 1 | Allows an application to receive SMS messages. |
| `RECEIVE_WAP_PUSH` | 1 | Allows an application to receive WAP push messages. |
| `RECORD_AUDIO` | 1 | Allows an application to record audio. |
| `SEND_SMS` | 1 | Allows an application to send SMS messages. |
| `USE_SIP` | 9 | Allows an application to use SIP service. |
| `UWB_RANGING` | 31 | Required to be able to range to devices using ultra-wideband. |
| `WRITE_CALENDAR` | 1 | Allows an application to write the user's calendar data. |
| `WRITE_CALL_LOG` | 16 | Allows an application to write and read the user's call log data. |
| `WRITE_CONTACTS` | 1 | Allows an application to write the user's contacts data. |
| `WRITE_EXTERNAL_STORAGE` | 4 | Allows an application to write to external storage. |

## Special access: declare it, and the user grants it in Settings (some only the system gives) (16)

| Permission | API | What for |
|---|---|---|
| `ACCESS_HID` | 37.1 | Required by apps wanting to query for and/or access Human Interface Device (HID) nodes using `HidManager`. |
| `INSTANT_APP_FOREGROUND_SERVICE` | 26 | Allows an instant app to create foreground services. |
| `LOADER_USAGE_STATS` | 30 | Allows a data loader to read a package's access logs. |
| `MANAGE_ASSISTANT_AUDIO` | 37.2 | Allows control of audio behavior related to Assistant experiences, including routing, mode change and volume control of the Assistant audio stream. |
| `MANAGE_CONTACTS` | 37.2 | Allows an application to manage user's contacts. |
| `MANAGE_EXTERNAL_STORAGE` | 30 | Allows an application a broad access to external storage in scoped storage. |
| `MANAGE_MEDIA` | 31 | Allows an application to modify and delete media files on this device or any connected storage device without user confirmation. |
| `MANAGE_ONGOING_CALLS` | 31 | Allows to query ongoing call details and manage ongoing calls |
| `MANAGE_PERIPHERAL_CUSTOMIZATION` | 37.1 | Allows an application to manage peripheral customization. |
| `PACKAGE_USAGE_STATS` | 23 | Allows an application to collect component usage statistics Declaring the permission implies intention to use the API and the user of the device can grant permission t… |
| `SCHEDULE_EXACT_ALARM` | 31 | Allows applications to use exact alarm APIs. |
| `SMS_FINANCIAL_TRANSACTIONS` (deprecated) | 29 | This constant was deprecated in API level 31. The API that used this permission is no longer functional. |
| `START_ACTIVITIES_ON_LOGIN_SCREEN` | ? | API under development Allows an application to launch activities on the login screen. |
| `SYSTEM_ALERT_WINDOW` | 1 | Allows an app to create windows using the type `WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY`, shown on top of all other apps. |
| `USE_ICC_AUTH_WITH_DEVICE_IDENTIFIER` | 31 | Allows to read device identifiers and use ICC based authentication like EAP-AKA. |
| `WRITE_SETTINGS` | 1 | Allows an application to read or write the system settings. |

## Normal: declaring it is enough (78)

| Permission | API | What for |
|---|---|---|
| `ACCESS_HIDDEN_PROFILES` | 35 | Allows applications to access profiles with `android.content.pm.UserProperties#PROFILE_API_VISIBILITY_HIDDEN` user property, e.g. |
| `ACCESS_LOCATION_EXTRA_COMMANDS` | 1 | Allows an application to access extra location provider commands. |
| `ACCESS_NETWORK_STATE` | 1 | Allows applications to access information about networks. |
| `ACCESS_NOTIFICATION_POLICY` | 23 | Marker permission for applications that wish to access notification policy. |
| `ACCESS_WIFI_STATE` | 1 | Allows applications to access information about Wi-Fi networks. |
| `BLUETOOTH` | 1 | Allows applications to connect to paired bluetooth devices. |
| `BLUETOOTH_ADMIN` | 1 | Allows applications to discover and pair bluetooth devices. |
| `BROADCAST_STICKY` | 1 | Allows an application to broadcast sticky intents. |
| `CALL_COMPANION_APP` | 29 | Allows an app which implements the `InCallService` API to be eligible to be enabled as a calling companion app. |
| `CAPTURE_KEYBOARD` | 36.1 | Allows the currently focused application to be able to consume keys before Android system get chance to process system keys and shortcuts. |
| `CHANGE_NETWORK_STATE` | 1 | Allows applications to change network connectivity state. |
| `CHANGE_WIFI_MULTICAST_STATE` | 4 | Allows applications to enter Wi-Fi Multicast mode. |
| `CHANGE_WIFI_STATE` | 1 | Allows applications to change Wi-Fi connectivity state. |
| `CREDENTIAL_MANAGER_QUERY_CANDIDATE_CREDENTIALS` | 34 | Allows a browser to invoke the set of query apis to get metadata about credential candidates prepared during the CredentialManager.prepareGetCredential API. |
| `CREDENTIAL_MANAGER_SET_ALLOWED_PROVIDERS` | 34 | Allows specifying candidate credential providers to be queried in Credential Manager get flows, or to be preferred as a default in the Credential Manager create flows. |
| `CREDENTIAL_MANAGER_SET_ORIGIN` | 34 | Allows a browser to invoke credential manager APIs on behalf of another RP. |
| `DETECT_SCREEN_CAPTURE` | 34 | Allows an application to get notified when a screen capture of its windows is attempted. |
| `DETECT_SCREEN_RECORDING` | 35 | Allows an application to get notified when it is being recorded. |
| `DISABLE_KEYGUARD` | 1 | Allows applications to disable the keyguard if it is not secure. |
| `ENFORCE_UPDATE_OWNERSHIP` | 34 | Allows an application to indicate via `PackageInstaller.SessionParams.setRequestUpdateOwnership(boolean)` that it has the intention of becoming the update owner. |
| `EXECUTE_APP_FUNCTIONS` | 36 | Allows an application to perform actions on behalf of users inside of applications. |
| `EXPAND_STATUS_BAR` | 1 | Allows an application to expand or collapse the status bar. |
| `FOREGROUND_SERVICE` | 28 | Allows a regular application to use `Service.startForeground`. |
| `FOREGROUND_SERVICE_CAMERA` | 34 | Allows a regular application to use `Service.startForeground` with the type "camera". |
| `FOREGROUND_SERVICE_CONNECTED_DEVICE` | 34 | Allows a regular application to use `Service.startForeground` with the type "connectedDevice". |
| `FOREGROUND_SERVICE_DATA_SYNC` | 34 | Allows a regular application to use `Service.startForeground` with the type "dataSync". |
| `FOREGROUND_SERVICE_HEALTH` | 34 | Allows a regular application to use `Service.startForeground` with the type "health". |
| `FOREGROUND_SERVICE_LOCATION` | 34 | Allows a regular application to use `Service.startForeground` with the type "location". |
| `FOREGROUND_SERVICE_MEDIA_PLAYBACK` | 34 | Allows a regular application to use `Service.startForeground` with the type "mediaPlayback". |
| `FOREGROUND_SERVICE_MEDIA_PROCESSING` | 35 | Allows a regular application to use `Service.startForeground` with the type "mediaProcessing". |
| `FOREGROUND_SERVICE_MEDIA_PROJECTION` | 34 | Allows a regular application to use `Service.startForeground` with the type "mediaProjection". |
| `FOREGROUND_SERVICE_MICROPHONE` | 34 | Allows a regular application to use `Service.startForeground` with the type "microphone". |
| `FOREGROUND_SERVICE_PHONE_CALL` | 34 | Allows a regular application to use `Service.startForeground` with the type "phoneCall". |
| `FOREGROUND_SERVICE_REMOTE_MESSAGING` | 34 | Allows a regular application to use `Service.startForeground` with the type "remoteMessaging". |
| `FOREGROUND_SERVICE_SPECIAL_USE` | 34 | Allows a regular application to use `Service.startForeground` with the type "specialUse". |
| `FOREGROUND_SERVICE_SYSTEM_EXEMPTED` | 34 | Allows a regular application to use `Service.startForeground` with the type "systemExempted". |
| `GET_PACKAGE_SIZE` | 1 | Allows an application to find out the space used by any package. |
| `HIGH_SAMPLING_RATE_SENSORS` | 31 | Allows an app to access sensor data with a sampling rate greater than 200 Hz. |
| `INSTALL_SHORTCUT` | 19 | Allows an application to install a shortcut in Launcher. |
| `INTERNET` | 1 | Allows applications to open network sockets. |
| `KILL_BACKGROUND_PROCESSES` | 8 | Allows an application to call `ActivityManager.killBackgroundProcesses(String)`. |
| `MANAGE_OWN_CALLS` | 26 | Allows a calling application which manages its own calls through the self-managed `ConnectionService` APIs. |
| `MODIFY_AUDIO_SETTINGS` | 1 | Allows an application to modify global audio settings. |
| `NFC` | 9 | Allows applications to perform I/O operations over NFC. |
| `NFC_PAYMENT_AID_CE` | ? | API under development Allows applications to register Card Emulation services. |
| `NFC_PAYMENT_AID_READER` | ? | API under development Allows applications to read external NFC cards. |
| `NFC_PREFERRED_PAYMENT_INFO` | 30 | Allows applications to receive NFC preferred payment service information. |
| `NFC_TRANSACTION_EVENT` | 28 | Allows applications to receive NFC transaction events. |
| `POST_PROMOTED_NOTIFICATIONS` | 36.1 | Required for apps to post promoted notifications. |
| `QUERY_ALL_PACKAGES` | 30 | Allows query of any normal app on the device, regardless of manifest declarations. |
| `READ_ASSIST_STRUCTURE_SCREEN_CONTENT` | 37 | Allows an assistant application to read screen content in the AssistStructure. |
| `READ_COLOR_ZONES` | 36 | Allows an application to read the aggregated color zones on the screen for use cases like TV ambient backlight usages. |
| `READ_SYNC_SETTINGS` | 1 | Allows applications to read the sync settings. |
| `READ_SYNC_STATS` | 1 | Allows applications to read the sync stats. |
| `RECEIVE_BOOT_COMPLETED` | 1 | Allows an application to receive the `Intent.ACTION_BOOT_COMPLETED` that is broadcast after the system finishes booting. |
| `REORDER_TASKS` | 1 | Allows an application to change the Z-order of tasks. |
| `REQUEST_COMPANION_PROFILE_GLASSES` | 34 | Allows app to request to be associated with a device via `CompanionDeviceManager` as "glasses" |
| `REQUEST_COMPANION_PROFILE_WATCH` | 31 | Allows app to request to be associated with a device via `CompanionDeviceManager` as a "watch" |
| `REQUEST_COMPANION_RUN_IN_BACKGROUND` | 26 | Allows a companion app to run in the background. |
| `REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND` | 31 | Allows a companion app to start a foreground service from the background. |
| `REQUEST_COMPANION_USE_DATA_IN_BACKGROUND` | 26 | Allows a companion app to use data in the background. |
| `REQUEST_DELETE_PACKAGES` | 26 | Allows an application to request deleting packages. |
| `REQUEST_IGNORE_BATTERY_OPTIMIZATIONS` | 23 | Permission an application must hold in order to use `Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS`. |
| `REQUEST_PASSWORD_COMPLEXITY` | 29 | Allows an application to request the screen lock complexity and prompt users to update the screen lock to a certain complexity level. |
| `RUN_USER_INITIATED_JOBS` | 34 | Allows applications to use the user-initiated jobs API. |
| `SET_ALARM` | 9 | Allows an application to broadcast an Intent to set an alarm for the user. |
| `SET_WALLPAPER` | 1 | Allows applications to set the wallpaper. |
| `SET_WALLPAPER_HINTS` | 1 | Allows applications to set the wallpaper hints. |
| `TRANSMIT_IR` | 19 | Allows using the device's IR transmitter, if available. |
| `UPDATE_PACKAGES_WITHOUT_USER_ACTION` | 31 | Allows an application to indicate via `PackageInstaller.SessionParams.setRequireUserAction(int)` that user action should not be required for an app update. |
| `USE_BIOMETRIC` | 28 | Allows an app to use device supported biometric modalities. |
| `USE_FINGERPRINT` (deprecated) | 23 | This constant was deprecated in API level 28. Applications should request `USE_BIOMETRIC` instead Allows an app to use fingerprint hardware. |
| `USE_FULL_SCREEN_INTENT` | 29 | Required for apps targeting `Build.VERSION_CODES.Q` that want to use `notification full screen intents`. |
| `USE_LOCATION_BUTTON` | 37 | Allows an app use location button, which grants temporary location permission when a user clicks the button. |
| `USE_PINNED_WINDOWING_LAYER` | 37 | Allows an application to use `ActivityManager.AppTask.WINDOWING_LAYER_PINNED` for its Tasks, typically requested via `ActivityManager.AppTask.requestWindowingLayer(int… |
| `VIBRATE` | 1 | Allows access to the vibrator. |
| `WAKE_LOCK` | 1 | Allows using PowerManager WakeLocks to keep processor from sleeping or screen from dimming. |
| `WRITE_SYNC_SETTINGS` | 1 | Allows applications to write the sync settings. |

## The system's: an app doesn't get them (144)

`BATTERY_STATS`, `BIND_ACCESSIBILITY_SERVICE`, `BIND_APP_FUNCTION_SERVICE`, `BIND_AUTOFILL_SERVICE`, `BIND_CALL_REDIRECTION_SERVICE`, `BIND_CARRIER_MESSAGING_CLIENT_SERVICE`, `BIND_CARRIER_SERVICES`, `BIND_CHOOSER_TARGET_SERVICE`, `BIND_CONDITION_PROVIDER_SERVICE`, `BIND_CONTENT_RESTRICTION_SERVICE`, `BIND_CONTENT_SAFETY_SERVICE`, `BIND_CREDENTIAL_PROVIDER_SERVICE`, `BIND_DATA_MIGRATION_FOR_PRIVATECOMPUTE`, `BIND_DEVICE_ADMIN`, `BIND_DREAM_SERVICE`, `BIND_INCALL_SERVICE`, `BIND_INPUT_METHOD`, `BIND_MIDI_DEVICE_SERVICE`, `BIND_NFC_SERVICE`, `BIND_NOTIFICATION_LISTENER_SERVICE`, `BIND_PCC_EGRESS_SERVICE`, `BIND_PRINT_SERVICE`, `BIND_QUICK_ACCESS_WALLET_SERVICE`, `BIND_REMOTEVIEWS`, `BIND_SCREENING_SERVICE`, `BIND_TELECOM_CONNECTION_SERVICE`, `BIND_TEXT_SERVICE`, `BIND_TV_AD_SERVICE`, `BIND_TV_INPUT`, `BIND_TV_INTERACTIVE_APP`, `BIND_VISUAL_VOICEMAIL_SERVICE`, `BIND_VOICE_INTERACTION`, `BIND_VPN_SERVICE`, `BIND_VR_LISTENER_SERVICE`, `BIND_WALLPAPER`, `CHANGE_CONFIGURATION`, `CLEAR_APP_CACHE`, `DELETE_CACHE_FILES`, `EXECUTE_APP_ACTION`, `GET_ACCOUNTS_PRIVILEGED`, `GLOBAL_SEARCH`, `INSTALL_PACKAGES_AS_REGISTERED_APP_STORE`, `LAUNCH_CAPTURE_CONTENT_ACTIVITY_FOR_NOTE`, `LOCK_APPS`, `MANAGE_DEVICE_LOCK_STATE`, `MANAGE_DEVICE_POLICY_ACCESSIBILITY`, `MANAGE_DEVICE_POLICY_ACCOUNT_MANAGEMENT`, `MANAGE_DEVICE_POLICY_ACROSS_USERS`, `MANAGE_DEVICE_POLICY_ACROSS_USERS_FULL`, `MANAGE_DEVICE_POLICY_ACROSS_USERS_SECURITY_CRITICAL`, `MANAGE_DEVICE_POLICY_AIRPLANE_MODE`, `MANAGE_DEVICE_POLICY_APPS_CONTROL`, `MANAGE_DEVICE_POLICY_APP_FUNCTIONS`, `MANAGE_DEVICE_POLICY_APP_RESTRICTIONS`, `MANAGE_DEVICE_POLICY_APP_USER_DATA`, `MANAGE_DEVICE_POLICY_ASSIST_CONTENT`, `MANAGE_DEVICE_POLICY_AUDIO_OUTPUT`, `MANAGE_DEVICE_POLICY_AUTOFILL`, `MANAGE_DEVICE_POLICY_BACKUP_SERVICE`, `MANAGE_DEVICE_POLICY_BLOCK_UNINSTALL`, `MANAGE_DEVICE_POLICY_BLUETOOTH`, `MANAGE_DEVICE_POLICY_BUGREPORT`, `MANAGE_DEVICE_POLICY_CALLS`, `MANAGE_DEVICE_POLICY_CAMERA`, `MANAGE_DEVICE_POLICY_CAMERA_TOGGLE`, `MANAGE_DEVICE_POLICY_CERTIFICATES`, `MANAGE_DEVICE_POLICY_COMMON_CRITERIA_MODE`, `MANAGE_DEVICE_POLICY_CONTENT_PROTECTION`, `MANAGE_DEVICE_POLICY_DEBUGGING_FEATURES`, `MANAGE_DEVICE_POLICY_DEFAULT_SMS`, `MANAGE_DEVICE_POLICY_DEVICE_IDENTIFIERS`, `MANAGE_DEVICE_POLICY_DISPLAY`, `MANAGE_DEVICE_POLICY_FACTORY_RESET`, `MANAGE_DEVICE_POLICY_FUN`, `MANAGE_DEVICE_POLICY_INPUT_METHODS`, `MANAGE_DEVICE_POLICY_INSTALL_UNKNOWN_SOURCES`, `MANAGE_DEVICE_POLICY_KEEP_UNINSTALLED_PACKAGES`, `MANAGE_DEVICE_POLICY_KEYGUARD`, `MANAGE_DEVICE_POLICY_LOCALE`, `MANAGE_DEVICE_POLICY_LOCATION`, `MANAGE_DEVICE_POLICY_LOCK`, `MANAGE_DEVICE_POLICY_LOCK_CREDENTIALS`, `MANAGE_DEVICE_POLICY_LOCK_SCREEN_MESSAGE`, `MANAGE_DEVICE_POLICY_LOCK_TASK`, `MANAGE_DEVICE_POLICY_MANAGED_SUBSCRIPTIONS`, `MANAGE_DEVICE_POLICY_METERED_DATA`, `MANAGE_DEVICE_POLICY_MICROPHONE`, `MANAGE_DEVICE_POLICY_MICROPHONE_TOGGLE`, `MANAGE_DEVICE_POLICY_MOBILE_NETWORK`, `MANAGE_DEVICE_POLICY_MODES_SYNC`, `MANAGE_DEVICE_POLICY_MODIFY_USERS`, `MANAGE_DEVICE_POLICY_MTE`, `MANAGE_DEVICE_POLICY_NEARBY_COMMUNICATION`, `MANAGE_DEVICE_POLICY_NETWORK_LOGGING`, `MANAGE_DEVICE_POLICY_ORGANIZATION_IDENTITY`, `MANAGE_DEVICE_POLICY_OVERRIDE_APN`, `MANAGE_DEVICE_POLICY_PACKAGE_STATE`, `MANAGE_DEVICE_POLICY_PHYSICAL_MEDIA`, `MANAGE_DEVICE_POLICY_PRINTING`, `MANAGE_DEVICE_POLICY_PRIVATE_DNS`, `MANAGE_DEVICE_POLICY_PROFILES`, `MANAGE_DEVICE_POLICY_PROFILE_INTERACTION`, `MANAGE_DEVICE_POLICY_PROXY`, `MANAGE_DEVICE_POLICY_QUERY_SYSTEM_UPDATES`, `MANAGE_DEVICE_POLICY_RESET_PASSWORD`, `MANAGE_DEVICE_POLICY_RESTRICT_PRIVATE_DNS`, `MANAGE_DEVICE_POLICY_RUNTIME_PERMISSIONS`, `MANAGE_DEVICE_POLICY_RUN_IN_BACKGROUND`, `MANAGE_DEVICE_POLICY_SAFE_BOOT`, `MANAGE_DEVICE_POLICY_SCREEN_CAPTURE`, `MANAGE_DEVICE_POLICY_SCREEN_CONTENT`, `MANAGE_DEVICE_POLICY_SECURITY_LOGGING`, `MANAGE_DEVICE_POLICY_SETTINGS`, `MANAGE_DEVICE_POLICY_SMS`, `MANAGE_DEVICE_POLICY_STATUS_BAR`, `MANAGE_DEVICE_POLICY_SUPPORT_MESSAGE`, `MANAGE_DEVICE_POLICY_SUSPEND_PERSONAL_APPS`, `MANAGE_DEVICE_POLICY_SYSTEM_APPS`, `MANAGE_DEVICE_POLICY_SYSTEM_DIALOGS`, `MANAGE_DEVICE_POLICY_SYSTEM_UPDATES`, `MANAGE_DEVICE_POLICY_THREAD_NETWORK`, `MANAGE_DEVICE_POLICY_TIME`, `MANAGE_DEVICE_POLICY_UNIVERSAL_CLIPBOARD`, `MANAGE_DEVICE_POLICY_USB_DATA_SIGNALLING`, `MANAGE_DEVICE_POLICY_USB_FILE_TRANSFER`, `MANAGE_DEVICE_POLICY_USERS`, `MANAGE_DEVICE_POLICY_VPN`, `MANAGE_DEVICE_POLICY_WALLPAPER`, `MANAGE_DEVICE_POLICY_WIFI`, `MANAGE_DEVICE_POLICY_WINDOWS`, `MANAGE_DEVICE_POLICY_WIPE_DATA`, `PROVIDE_OWN_AUTOFILL_SUGGESTIONS`, `PROVIDE_PRIVATE_COMPUTE_SERVICES`, `PROVIDE_REMOTE_CREDENTIALS`, `QUERY_APP_USAGE`, `READ_HOME_TIME_ZONE`, `READ_VOICEMAIL`, `RECEIVE_SENSITIVE_NOTIFICATIONS`, `REPOSITION_SELF_WINDOWS`, `REQUEST_INSTALL_PACKAGES`, `START_VIEW_APP_FEATURES`, `START_VIEW_PERMISSION_USAGE`, `SUBSCRIBE_TO_KEYGUARD_LOCKED_STATE`, `WRITE_VOICEMAIL`

## No protection level in the page (89)

Mostly the system's too; `perm NAME` before counting on one.

`ACCESS_BIOMETRIC_SENSOR_STRENGTHS`, `ACCESS_BLOBS_ACROSS_USERS`, `ACCESS_CHECKIN_PROPERTIES`, `ACCESS_LAUNCHER_DATA`, `ACCOUNT_MANAGER`, `APPLY_PICTURE_PROFILE`, `BIND_ALTERNATIVE_MESSAGE_TRANSPORT_SERVICE`, `BIND_APPWIDGET`, `BIND_CARRIER_MESSAGING_SERVICE`, `BIND_COMPANION_DEVICE_SERVICE`, `BIND_CONTROLS`, `BIND_QUICK_SETTINGS_TILE`, `BLUETOOTH_PRIVILEGED`, `BROADCAST_PACKAGE_REMOVED`, `BROADCAST_SMS`, `BROADCAST_WAP_PUSH`, `CALL_PRIVILEGED`, `CAPTURE_AUDIO_OUTPUT`, `CHANGE_COMPONENT_ENABLED_STATE`, `CONFIGURE_WIFI_DISPLAY`, `CONTROL_LOCATION_UPDATES`, `DELETE_PACKAGES`, `DELIVER_COMPANION_MESSAGES`, `DIAGNOSTIC`, `DUMP`, `FACTORY_TEST`, `GET_TASKS`, `HIDE_OVERLAY_WINDOWS`, `INSTALL_LOCATION_PROVIDER`, `INSTALL_PACKAGES`, `INTERACT_ACROSS_PROFILES`, `LAUNCH_MULTI_PANE_SETTINGS_DEEP_LINK`, `LOCATION_HARDWARE`, `MANAGE_DOCUMENTS`, `MANAGE_WIFI_INTERFACES`, `MANAGE_WIFI_NETWORK_SELECTION`, `MASTER_CLEAR`, `MEDIA_CONTENT_CONTROL`, `MEDIA_ROUTING_CONTROL`, `MODIFY_PHONE_STATE`, `MOUNT_FORMAT_FILESYSTEMS`, `MOUNT_UNMOUNT_FILESYSTEMS`, `OVERRIDE_MEDIA_SESSION_OWNER`, `OVERRIDE_WIFI_CONFIG`, `PERSISTENT_ACTIVITY`, `QUERY_ADVANCED_PROTECTION_MODE`, `READ_ASSISTANT_APP_SEARCH_DATA`, `READ_BASIC_PHONE_STATE`, `READ_DROPBOX_DATA`, `READ_HOME_APP_SEARCH_DATA`, `READ_INPUT_STATE`, `READ_LOGS`, `READ_NEARBY_STREAMING_POLICY`, `READ_PRECISE_PHONE_STATE`, `READ_SYSTEM_PREFERENCES`, `READ_UPDATE_ENGINE_LOGS`, `REBOOT`, `REQUEST_COMPANION_PROFILE_APP_STREAMING`, `REQUEST_COMPANION_PROFILE_AUTOMOTIVE_PROJECTION`, `REQUEST_COMPANION_PROFILE_COMPUTER`, `REQUEST_COMPANION_PROFILE_MEDICAL`, `REQUEST_COMPANION_PROFILE_NEARBY_DEVICE_STREAMING`, `REQUEST_COMPANION_SELF_MANAGED`, `REQUEST_OBSERVE_COMPANION_DEVICE_PRESENCE`, `REQUEST_OBSERVE_DEVICE_UUID_PRESENCE`, `RESTART_PACKAGES`, `SEND_RESPOND_VIA_MESSAGE`, `SET_ALWAYS_FINISH`, `SET_ANIMATION_SCALE`, `SET_BIOMETRIC_DIALOG_ADVANCED`, `SET_DEBUG_APP`, `SET_PREFERRED_APPLICATIONS`, `SET_PROCESS_LIMIT`, `SET_TIME`, `SET_TIME_ZONE`, `SHOW_POWER_MENU`, `SHOW_POWER_MENU_PRIVILEGED`, `SIGNAL_PERSISTENT_PROCESSES`, `START_FOREGROUND_SERVICES_FROM_BACKGROUND`, `STATUS_BAR`, `TURN_SCREEN_ON`, `TV_IMPLICIT_ENTER_PIP`, `UNINSTALL_SHORTCUT`, `UPDATE_DEVICE_STATS`, `USE_EXACT_ALARM`, `WRITE_APN_SETTINGS`, `WRITE_GSERVICES`, `WRITE_SECURE_SETTINGS`, `WRITE_SYSTEM_PREFERENCES`
