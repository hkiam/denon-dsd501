/* texts.h -- Texte im Programmspeicher (PSV-Adressen).  TXT_: ASCII, WTXT_: UTF-16 (erster Eintrag der Tabelle) */
#ifndef DSD501_TEXTS_H
#define DSD501_TEXTS_H

#define TXT_GETSYSCOMMAND_11                     0xbc00u   /* "\nGetSYSCommand_11\r\n" */
#define TXT_1_4_SPI_REQ_IO                       0xbc14u   /* "1/4 SPI_REQ_IO=" */
#define TXT_2_4_SPI_REQ_IO                       0xbc24u   /* "2/4 SPI_REQ_IO=" */
#define TXT_3_4_SPI_REQ_IO                       0xbc34u   /* "3/4 SPI_REQ_IO=" */
#define TXT_4_4_SPI_REQ_IO                       0xbc44u   /* "4/4 SPI_REQ_IO=" */
#define TXT_CRLF                                 0xbc54u   /* "\r\n" */
#define TXT_MIMETYPE_0X                          0xbc57u   /* "mimetype=0x%02x " */
#define TXT_PLAY_PAUSE                           0xbc68u   /* "\r\nplay/pause\r\n" */
#define TXT_333                                  0xbc77u   /* "\r\n333\r\n" */
#define TXT_AIRPLAY                              0xbc7fu   /* "AirPlay" */
#define TXT_AIRPLAY_BC87                         0xbc87u   /* "Airplay" */
#define TXT_STATE                                0xbc98u   /* "\r\nstate=" */
#define TXT_BLOCK_STATE                          0xbca1u   /* "\r\nblock state=" */
#define TXT_NO_CONNECTION                        0xbcb0u   /* "No Connection" */
#define TXT_NOT_SUPPORTED                        0xbcbeu   /* "Not Supported" */
#define TXT_NOW_PLAYING                          0xbcccu   /* "Now Playing" */
#define TXT_STOP                                 0xbcd8u   /* "Stop" */
#define TXT_AMP_MUTE_FLAG                        0xbcddu   /* "\rAMP_Mute_Flag=%d\r\n" */
#define TXT_TRACK                                0xbcf1u   /* "\r\ntrack*****************************************************..." */
#define TXT_ARTIST                               0xbd6eu   /* "\r\nartist****************************************************..." */
#define TXT_REG240_CMD_SETINPUTSOURCE_0X         0xbdaeu   /* "REG240_CMD_SetInputSource: 0x%02x \r\n" */
#define TXT_PLAY_CMD                             0xbdd3u   /* "play cmd=" */
#define TXT_COMMAND_SETNETCONTROL                0xbdddu   /* "\r\ncommand SetNetControl\r\n" */
#define TXT_COMMAND_0X11                         0xbdf7u   /* "\r\ncommand 0x11\r\n" */
#define TXT_FF                                   0xbe08u   /* "\r\nFF\r\n" */
#define TXT_FR                                   0xbe0fu   /* "\r\nFR\r\n" */
#define TXT_SETFRIENDLYNAME                      0xbe16u   /* "SetFriendlyName=%d" */
#define TXT_FRIENDLY_NAME                        0xbe29u   /* "Friendly name: " */
#define TXT_KEY_FRIENDYNAME                      0xbe39u   /* "cneDeron/Friendyname" */
#define TXT_BE4E                                 0xbe4eu   /* "%d" */
#define TXT_NETWORKING_IPCFG_CONFIG1_DHCPCLIENT  0xbe51u   /* "Networking/IpCfg/Config1/DHCPClient" */
#define TXT_BE75                                 0xbe75u   /* "%d.%d.%d.%d" */
#define TXT_NETWORKING_IPCFG_CONFIG1_IP          0xbe81u   /* "Networking/IpCfg/Config1/IP" */
#define TXT_NETWORKING_IPCFG_CONFIG1_MASK        0xbe9du   /* "Networking/IpCfg/Config1/Mask" */
#define TXT_NETWORKING_IPCFG_CONFIG1_DEFGW       0xbebbu   /* "Networking/IpCfg/Config1/DefGW" */
#define TXT_NETWORKING_IPCFG_CONFIG1_DNSSRV1     0xbedau   /* "Networking/IpCfg/Config1/DNSSrv1" */
#define TXT_NETWORKING_IPCFG_CONFIG1_DNSSRV2     0xbefbu   /* "Networking/IpCfg/Config1/DNSSrv2" */
#define TXT_NETWORKING_IPCFG_CONFIG1_PROXY       0xbf1cu   /* "Networking/IpCfg/Config1/Proxy" */
#define TXT_NETWORKING_IPCFG_CONFIG1_PROXYSERVER 0xbf3bu   /* "Networking/IpCfg/Config1/ProxyServer" */
#define TXT_NETWORKING_IPCFG_CONFIG1_PROXYSERVER_BF60 0xbf60u   /* "Networking/IpCfg/Config1/ProxyServerPort" */
#define TXT_AUTOADJUST_1                         0xbf89u   /* "\r\nAutoAdjust=1;\r\n" */
#define TXT_AUTOADJUST_0                         0xbf9bu   /* "\r\nAutoAdjust=0;\r\n" */
#define TXT_HTTP                                 0xbfadu   /* "http://" */
#define TXT_MMS                                  0xbfb5u   /* "mms://" */
#define TXT_TRIGGERSOURCECHANGE                  0xbfbcu   /* "\r\nTriggerSourceChange()\r\n" */
#define TXT_ALBUM                                0xbfd6u   /* "\r\nAlbum*******\r\n" */
#define TXT_GET_AMX_0X48                         0xbff8u   /* "\r\nget AMX 0x48 \r\n" */
#define TXT_GET_AMX_0X48_0X_0X_0X_0X_0X          0xc00au   /* "\r\nget AMX 0x48 0x%x 0x%x 0x%x 0x%x 0x%x\r\n" */
#define TXT_GET_NEXT                             0xc034u   /* "\r\nGet Next\r\n" */
#define TXT_CLEAR_DISPLAY_BUFFER                 0xc041u   /* "\r\nclear display buffer\r\n" */
#define TXT_DPMS_ENTERBSL                        0xc05au   /* "DPMS_EnterBSL\n\r" */
#define TXT_GET_REG_226                          0xc79au   /* "\r\nget reg_226\r\n" */
#define TXT_BCO_READY_AT                         0xc7aau   /* "BCO ready at (%d%%)\r\n" */
#define TXT_KEY_CONTRAST                         0xc7c1u   /* "cneDeron/Contrast" */
#define TXT_COMMUNICATIONSETTINGS_SHELL          0xc7d3u   /* "CommunicationSettings/Shell" */
#define TXT_KEY_MAXVOL                           0xc7efu   /* "cneDeron/MaxVol" */
#define TXT_KEY_STARVOLUME                       0xc7ffu   /* "cneDeron/StarVolume" */
#define TXT_KEY_CURRENTVOLUME                    0xc813u   /* "cneDeron/CurrentVolume" */
#define TXT_KEY_SOURCE                           0xc82au   /* "cneDeron/Source" */
#define TXT_KEY_AUTOADJUST                       0xc83au   /* "cneDeron/AutoAdjust" */
#define TXT_KEY_TIMEZONE                         0xc84eu   /* "cneDeron/TimeZone" */
#define TXT_KEY_SUMMERTIME                       0xc860u   /* "cneDeron/SummerTime" */
#define TXT_KEY_LANGUAGE                         0xc874u   /* "cneDeron/Language" */
#define TXT_KEY_SLEEPTIME                        0xc886u   /* "cneDeron/SleepTime" */
#define TXT_SYSTEMHOST_HOSTVERSION               0xc899u   /* "SystemHost/HostVersion" */
#define TXT_KEY_SOURCENAME1                      0xc8b0u   /* "cneDeron/SourceName1" */
#define TXT_KEY_SOURCENAME2                      0xc8c5u   /* "cneDeron/SourceName2" */
#define TXT_KEY_SOURCENAME3                      0xc8dau   /* "cneDeron/SourceName3" */
#define TXT_KEY_SOURCENAME4                      0xc8efu   /* "cneDeron/SourceName4" */
#define TXT_KEY_SOURCENAME5                      0xc904u   /* "cneDeron/SourceName5" */
#define TXT_KEY_SOURCENAME6                      0xc919u   /* "cneDeron/SourceName6" */
#define TXT_KEY_SOURCENAME7                      0xc92eu   /* "cneDeron/SourceName7" */
#define TXT_KEY_SOURCENAME8                      0xc943u   /* "cneDeron/SourceName8" */
#define TXT_KEY_SOURCENAME9                      0xc958u   /* "cneDeron/SourceName9" */
#define TXT_KEY_SOURCENAME10                     0xc96du   /* "cneDeron/SourceName10" */
#define TXT_KEY_SOURCENAME11                     0xc983u   /* "cneDeron/SourceName11" */
#define TXT_NETWORKING_IPCFG_DEVICENAME          0xc999u   /* "Networking/IpCfg/DeviceName" */
#define TXT_KEY_COUNTRY                          0xc9b5u   /* "cneDeron/Country" */
#define TXT_KEY_AUTOSTANDBY                      0xc9c6u   /* "cneDeron/AutoStandby" */
#define TXT_KEY_NETWORKSETUP                     0xc9dbu   /* "cneDeron/NetworkSetup" */
#define TXT_KEY_LANGUAGESETUP                    0xc9f1u   /* "cneDeron/LanguageSetup" */
#define TXT_KEY_CLOCKSETUP                       0xca08u   /* "cneDeron/ClockSetup" */
#define TXT_BOOTLOADER_2                         0xca1cu   /* "..Bootloader 2\r\n" */
#define TXT_SYSTEM_ERROR                         0xca2du   /* "...System error\r\n" */
#define TXT_REQUEST_A_REBOOT                     0xca3fu   /* "...Request a reboot\r\n" */
#define TXT_0X26_FOR_APP_GOTO_BL2                0xca55u   /* "0x26 for APP goto BL2\r\n" */
#define TXT_EXCEPTION                            0xca6du   /* "exception...\r\n" */
#define TXT_0X32_0X_0X                           0xca7cu   /* "\r\n0x32 0x%02x,0x%02x\r\n " */
#define TXT_NO_IP_ADDRESS_ASSIGNED_AUTO_IP_OR_DH 0xca94u   /* "No IP Address assigned (auto-ip or DHCP still in progress)\r\n..." */
#define TXT_STATIC_IP_ADDRESS_ASSIGNED           0xcad1u   /* "Static IP Address assigned\r\n" */
#define TXT_DHCP_OFF                             0xcaeeu   /* "DHCP Off\r\n " */
#define TXT_DHCP_OFF_CAFA                        0xcafau   /* "DHCP: Off" */
#define TXT_DHCP_IP_ADDRESS_ASSIGNED             0xcb04u   /* "DHCP IP Address assigned\r\n" */
#define TXT_DHCP_ON                              0xcb1fu   /* "DHCP On\r\n " */
#define TXT_DHCP_ON_CB2A                         0xcb2au   /* "DHCP: On" */
#define TXT_AUTO_IP_ADDRESS_ASSIGNED             0xcb33u   /* "Auto IP Address assigned\r\n" */
#define TXT_AUTO_IP                              0xcb4eu   /* "Auto IP\r\n " */
#define TXT_REGISTER_81_0X_0X                    0xcb59u   /* "register 81 :0x%02x 0x%02x\r\n " */
#define TXT_STREAMFILETYPE_AIRPLAY               0xcb77u   /* "StreamFileType:Airplay...!!!\r\n" */
#define TXT_STREAMFILETYPE_IPOD_OVER_USB         0xcb96u   /* "StreamFileType:iPod over USB...!!!\r\n" */
#define TXT_STREAMFILETYPE_INTERNAL_RADIO        0xcbbbu   /* "StreamFileType:Internal Radio\r\n" */
#define TXT_STREAMFILETYPE_USB                   0xcbdbu   /* "StreamFileType:USB\r\n" */
#define TXT_STREAMFILETYPE_UPNP                  0xcbf0u   /* "StreamFileType:uPnP\r\n" */
#define TXT_STREAMFILETYPE_DMR                   0xcc06u   /* "StreamFileType:DMR\r\n" */
#define TXT_STREAMFILETYPE_NONE                  0xcc1bu   /* "StreamFileType:none\r\n" */
#define TXT_EXIST_STANDBY_MODE                   0xcc31u   /* "Exist Standby mode\n\r" */
#define TXT_REGISTER_106_0X_0X                   0xcc47u   /* "register 106 :0x%02x 0x%02x\r\n " */
#define TXT_WPS_TIMEOUT_QQ                       0xcc66u   /* "\nwps timeout QQ\r\n" */
#define TXT_0X41_JBC_FAILURE                     0xcc78u   /* "0x41\tJBC failure\r\n" */
#define TXT_READANSWERPACKET_3_0X                0xcc8bu   /* "ReadAnswerPacket[3] :0x%02x\r\n " */
#define TXT_THE_LAPTOP_OR_PC_IS_CONNECT_TO_THE_D 0xccaau   /* "\nthe laptop or PC is connect to the device under JBC\r\n" */
#define TXT_JBC_SUCCESS                          0xcce1u   /* "\nJBC success\r\n" */
#define TXT_REGISTER_82_0X_0X                    0xccf0u   /* "register 82 :0x%02x 0x%02x\r\n " */
#define TXT_REGISTER_122_0X                      0xcd0eu   /* "register 122 :0x%02x\r\n " */
#define TXT_IPOD_UNDOCK                          0xcd26u   /* "\niPod undock\r\n" */
#define TXT_IPOD_DOCK                            0xcd35u   /* "\niPod dock\r\n" */
#define TXT_PREVENT                              0xcd42u   /* "****** Prevent ******\r\n " */
#define TXT_0XE1                                 0xcd5bu   /* "-->0xE1\r\n " */
#define TXT_BUSY                                 0xcd66u   /* "****** Busy ******\r\n " */
#define TXT_0XDF                                 0xcd7cu   /* "-->0xDF\r\n " */
#define TXT_ALLOW                                0xcd87u   /* "****** Allow ******\r\n " */
#define TXT_0XE2                                 0xcd9eu   /* "-->0xE2\r\n " */
#define TXT_IPOD_DOCK_CHANGE_TO_REMOTE           0xcda9u   /* "ipod dock change to remote\r\n" */
#define TXT_DHCP_ON_CDC6                         0xcdc6u   /* "DHCP on\r\n " */
#define TXT_DHCP_OFF_CDD1                        0xcdd1u   /* "DHCP off\r\n " */
#define TXT_UPDATE_OK                            0xcdddu   /* "Update OK !! \n\r" */
#define TXT_DOWNLOAD_OK                          0xcdedu   /* "Download OK !! \n\r" */
#define TXT_DOWNLOAD_ERROR_CRC_ERROR             0xcdffu   /* "Download Error(CRC Error) !! \n\r" */
#define TXT_DECRYPTION_ERROR                     0xce1fu   /* "Decryption error !! \n\r" */
#define TXT_NO_NETWORK_CONNECTION                0xce36u   /* "No network connection !! \n\r" */
#define TXT_NO_USB_MEDIA_PRESENT                 0xce52u   /* "No USB media present !! \n\r" */
#define TXT_FILE_NOT_FOUND                       0xce6du   /* "File not found !! \n\r" */
#define TXT_OUT_OF_MEMORY                        0xce82u   /* "Out of memory !! \n\r" */
#define TXT_UPDATE_PROGRESS                      0xce96u   /* "Update progress %d!!\n\r" */
#define TXT_EIMG_MIN                             0xceadu   /* "EIMG : %d%% %dmin\n\r" */
#define TXT_DPMS_LOGIN_OK                        0xcec1u   /* "DPMS: Login OK!!\n\r" */
#define TXT_DPMS_LOGIN_NG                        0xced4u   /* "DPMS: Login NG!!\n\r" */
#define TXT_DPMS_BUSY                            0xcee7u   /* "DPMS: Busy!!\n\r" */
#define TXT_DPMS_CONNCTION_ERROR                 0xcef6u   /* "DPMS: Connction error!!\n\r" */
#define TXT_DPMS_DOWNLOAD_OK                     0xcf10u   /* "DPMS: Download OK!!\n\r" */
#define TXT_DPMS_DOWNLOAD_NG                     0xcf26u   /* "DPMS: Download NG!!\n\r" */
#define TXT_DPMS_CONNSCTION_ERROR                0xcf3cu   /* "DPMS: Connsction error!!\n\r" */
#define TXT_GET_IPOD_POWER_AND_BATTERY_STATUS    0xcf57u   /* "Get iPod Power and Battery Status: " */
#define TXT_EXTERNAL_POWER_NO_CHARGING           0xcf7bu   /* "External power, no charging\r\n" */
#define TXT_EXTERNAL_POWER_BATTERY_CHARGING      0xcf99u   /* "External power, battery charging\r\n" */
#define TXT_EXTERNAL_POWER_BATTERY_CHARGED       0xcfbcu   /* "External power, battery charged\r\n" */
#define TXT_UNKNOW                               0xcfdeu   /* "Unknow\r\n" */
#define TXT_NTP                                  0xcfe7u   /* "\r\nNTP*******************************************************..." */
#define TXT_BEGIN                                0xd028u   /* "----BEGIN\r\n" */
#define TXT_END                                  0xd034u   /* "----END\r\n" */
#define TXT_WIFIQUALITY                          0xd03eu   /* "WiFiQuality = %d\n\r " */
#define TXT_TEST_MODE_ON                         0xd052u   /* "\r\ntest mode on\r\n" */
#define TXT_TEST_MODE_OFF                        0xd063u   /* "\r\ntest mode off\r\n" */
#define TXT_MAC_ADDRESS                          0xd075u   /* "MAC Address:" */
#define TXT_IP_ADDRESS                           0xd082u   /* "IP Address:" */
#define TXT_PRIMARY_DNS                          0xd08eu   /* "Primary DNS:" */
#define TXT_SECONDARY_DNS                        0xd09bu   /* "Secondary DNS:" */
#define TXT_GET_CONTRAST                         0xd0aau   /* "get contrast\r\n" */
#define TXT_GET_SHELL                            0xd0b9u   /* "get Shell\r\n" */
#define TXT_TELNET                               0xd0c5u   /* "TELNET" */
#define TXT_GET_MAXVOL                           0xd0ccu   /* "get MaxVol\r\n" */
#define TXT_GET_STARTVOLUME                      0xd0d9u   /* "get StartVolume\r\n" */
#define TXT_GET_CURRENTVOL                       0xd0ebu   /* "get CurrentVol\r\n" */
#define TXT_LOUDNESS_ON                          0xd0fcu   /* "\r\n Loudness on\r\n" */
#define TXT_LOUDNESS_OFF                         0xd10du   /* "\r\n Loudness off\r\n" */
#define TXT_GET_SOURCE                           0xd11fu   /* "get Source\r\n" */
#define TXT_GET_AUTOADJUST                       0xd12cu   /* "get AutoAdjust\r\n" */
#define TXT_GET_TIMEZONE                         0xd13du   /* "get TimeZone\r\n" */
#define TXT_GET_SUMMERTIME                       0xd14cu   /* "get SummerTime\r\n" */
#define TXT_GET_FRIENDLY_NAME                    0xd15du   /* "get Friendly name\r\n" */
#define TXT_GET_LANGUAGE                         0xd171u   /* "get language\r\n" */
#define TXT_GET_SLEEPTIME                        0xd180u   /* "get SleepTime\r\n" */
#define TXT_GET_HOST_VERSION                     0xd190u   /* "get host version\r\n" */
#define TXT_REWRITE_HOST_VERSION                 0xd1a3u   /* "rewrite host version\r\n" */
#define TXT_GET_SNAME1                           0xd1bau   /* "get SName1\r\n" */
#define TXT_GET_SNAME2                           0xd1c7u   /* "get SName2\r\n" */
#define TXT_GET_SNAME3                           0xd1d4u   /* "get SName3\r\n" */
#define TXT_GET_SNAME4                           0xd1e1u   /* "get SName4\r\n" */
#define TXT_GET_SNAME5                           0xd1eeu   /* "get SName5\r\n" */
#define TXT_GET_SNAME6                           0xd1fbu   /* "get SName6\r\n" */
#define TXT_GET_SNAME10                          0xd208u   /* "get SName10\r\n" */
#define TXT_GET_SNAME11                          0xd216u   /* "get SName11\r\n" */
#define TXT_GET_DEVICE_NAME                      0xd224u   /* "get device name\r\n" */
#define TXT_REWRITE_DEVICE_NAME                  0xd236u   /* "rewrite device name\r\n" */
#define TXT_GET_COUNTRY                          0xd24cu   /* "get Country\r\n" */
#define TXT_REWRITE_COUNTRY_CODE                 0xd25au   /* "rewrite Country code\r\n" */
#define TXT_GET_AUTOSTANDBY                      0xd271u   /* "get AutoStandby\r\n" */
#define TXT_GET_NETWORK_CONTROL                  0xd283u   /* "get Network control\r\n" */
#define TXT_GET_LANGUAGESETUP                    0xd299u   /* "get LanguageSetup\r\n" */
#define TXT_GET_CLOCKSETUP                       0xd2adu   /* "get ClockSetup\r\n" */
#define TXT_SSID                                 0xd2beu   /* "\r\nSSID: " */
#define TXT_REG64                                0xd2c7u   /* "\r\nREG64: %d, %d, %d, %d\r\n" */
#define TXT_4_3_1                                0xd2e1u   /* "*4 3 1 %d*\r\n" */
#define TXT_NETWORKING_JBCONNECT_JBCSSIDMA1SETUP 0xd2eeu   /* "Networking/JBCONNECT/JBCSSIDMA1Setup_" */
#define TXT_POWERONFORSURETIMER_UP               0xd314u   /* "PowerOnForSureTimer up...\r\n" */
#define TXT_SPI_TIMEOUT                          0xd330u   /* "SPI Timeout...\r\n" */
#define TXT_VIEW_ID_MSG                          0xd350u   /* "<view id="msg">" */
#define TXT_LINE0                                0xd360u   /* "line0: " */
#define TXT_NETWORK_PROBLEM                      0xd368u   /* "Network problem" */
#define TXT_Q_CONNCTION_ERROR                    0xd378u   /* "Q: Connction error!!\n\r" */
#define TXT_CONNECTION_DOWN                      0xd38fu   /* "Connection Down" */
#define TXT_SERVER_DISCONNECTED                  0xd39fu   /* "Server Disconnected" */
#define TXT_SERVER_ERROR                         0xd3b3u   /* "Server Error" */
#define TXT_GG                                   0xd3c0u   /* "\r\nGG\r\n" */
#define TXT_NO_DEVICE                            0xd3c7u   /* "No Device" */
#define TXT_NO_ARTIST                            0xd3d1u   /* "\r\nno artist\r\n" */
#define TXT_BUFLVL                               0xd3dfu   /* "\r\nbuflvl:" */
#define TXT_100                                  0xd3e9u   /* "100" */
#define TXT_PAUSE                                0xd3edu   /* "pause" */
#define TXT_EMPTY                                0xd3f3u   /* "empty" */
#define TXT_SSID_D417                            0xd417u   /* "<ssid>" */
#define TXT_QUALITY                              0xd41eu   /* "<quality>" */
#define TXT_SUPPORTED                            0xd428u   /* "<supported>" */
#define TXT_BSS_LIST                             0xd434u   /* "</bss_list>" */
#define TXT_TRUE                                 0xd440u   /* "true" */
#define TXT_USBAUTOPLAYSTART                     0xd445u   /* "\r\nUSBAutoPlayStart\n\r" */
#define TXT_REG_WR_72                            0xd45bu   /* "reg wr 72" */
#define TXT_H_AUX_D7A6                           0xd7a6u   /* "H-AUX" */
#define TXT_VOLUME                               0xd7acu   /* "Volume %2d " */
#define TXT_D7B8                                 0xd7b8u   /* " (%2d)" */
#define TXT_WPS_PIN                              0xd7bfu   /* "WPS (PIN)" */
#define TXT_D7C9                                 0xd7c9u   /* "  %2d " */
#define TXT_TEST_MODE                            0xd7d0u   /* "Test Mode %2d " */
#define TXT_12H                                  0xd7dfu   /* "(+12H)" */
#define TXT_11H                                  0xd7e6u   /* "(+11H)" */
#define TXT_10H                                  0xd7edu   /* "(+10H)" */
#define TXT_9H                                   0xd7f4u   /* "(+9H)" */
#define TXT_8H                                   0xd7fau   /* "(+8H)" */
#define TXT_7H                                   0xd800u   /* "(+7H)" */
#define TXT_6H                                   0xd806u   /* "(+6H)" */
#define TXT_5H                                   0xd80cu   /* "(+5H)" */
#define TXT_4H                                   0xd812u   /* "(+4H)" */
#define TXT_3H                                   0xd818u   /* "(+3H)" */
#define TXT_2H                                   0xd81eu   /* "(+2H)" */
#define TXT_1H                                   0xd824u   /* "(+1H)" */
#define TXT_0H                                   0xd82au   /* "(0H)" */
#define TXT_1H_D82F                              0xd82fu   /* "(-1H)" */
#define TXT_2H_D835                              0xd835u   /* "(-2H)" */
#define TXT_3H_D83B                              0xd83bu   /* "(-3H)" */
#define TXT_4H_D841                              0xd841u   /* "(-4H)" */
#define TXT_5H_D847                              0xd847u   /* "(-5H)" */
#define TXT_6H_D84D                              0xd84du   /* "(-6H)" */
#define TXT_7H_D853                              0xd853u   /* "(-7H)" */
#define TXT_8H_D859                              0xd859u   /* "(-8H)" */
#define TXT_9H_D85F                              0xd85fu   /* "(-9H)" */
#define TXT_10H_D865                             0xd865u   /* "(-10H)" */
#define TXT_11H_D86C                             0xd86cu   /* "(-11H)" */
#define TXT_12H_D873                             0xd873u   /* "(-12H)" */
#define TXT_12H_MAGADAN_TIME                     0xd87au   /* "+12H(Magadan Time)" */
#define TXT_11H_VLADIVOSTOK_TIME                 0xd88du   /* "+11H(Vladivostok Time)" */
#define TXT_10H_AUSTRALIAN_EASTERN_STANDARD_TIME 0xd8a4u   /* "+10H (Australian Eastern Standard Time)" */
#define TXT_10H_YAKUTSK_TIME                     0xd8ccu   /* "+10H(Yakutsk Time)" */
#define TXT_9H_JAPAN_STANDARD_TIME               0xd8dfu   /* "+9H (Japan Standard Time)" */
#define TXT_9H_KOREA_STANDARD_TIME               0xd8f9u   /* "+9H (Korea Standard Time)" */
#define TXT_9H_IRKUTSK_TIME                      0xd913u   /* "+9H (Irkutsk Time)" */
#define TXT_8H_CHINESE_STANDARD_TIME             0xd926u   /* "+8H (Chinese Standard Time)" */
#define TXT_8H_AUSTRALIAN_WESTERN_STANDARD_TIME  0xd942u   /* "+8H (Australian Western Standard Time)" */
#define TXT_8H_KRASNOYARSK_TIME                  0xd969u   /* "+8H (Krasnoyarsk Time)" */
#define TXT_7H_OMSK_TIME                         0xd980u   /* "+7H (Omsk Time)" */
#define TXT_6H_YEKATERINBURG_TIME                0xd990u   /* "+6H (Yekaterinburg Time)" */
#define TXT_5H_D9A9                              0xd9a9u   /* "+5H" */
#define TXT_4H_MOSCOW_STANDARD_TIME              0xd9adu   /* "+4H (Moscow Standard Time)" */
#define TXT_3H_KALININGRAD_TIME                  0xd9c8u   /* "+3H (Kaliningrad Time)" */
#define TXT_2H_EASTERN_EUROPEAN_TIME             0xd9dfu   /* "+2H (Eastern European Time)" */
#define TXT_1H_CENTRAL_EUROPEAN_TIME             0xd9fbu   /* "+1H (Central European Time)" */
#define TXT_0H_GREENWICH_MEAN_TIME               0xda17u   /* "0H (Greenwich Mean Time)" */
#define TXT_0H_WESTERN_EUROPEAN_TIME             0xda30u   /* "0H (Western European Time)" */
#define TXT_1H_DA4B                              0xda4bu   /* "-1H" */
#define TXT_2H_DA4F                              0xda4fu   /* "-2H" */
#define TXT_3H_DA53                              0xda53u   /* "-3H" */
#define TXT_4H_ATLANTIC_STANDARD_TIME            0xda57u   /* "-4H (Atlantic Standard Time)" */
#define TXT_5H_EASTERN_STANDARD_TIME             0xda74u   /* "-5H (Eastern Standard Time)" */
#define TXT_6H_CENTRAL_STANDARD_TIME             0xda90u   /* "-6H (Central Standard Time)" */
#define TXT_7H_MOUNTAIN_STANDARD_TIME            0xdaacu   /* "-7H (Mountain Standard Time)" */
#define TXT_8H_PACIFIC_STANDARD_TIME             0xdac9u   /* "-8H (Pacific Standard Time)" */
#define TXT_9H_ALASKA_STANDARD_TIME              0xdae5u   /* "-9H (Alaska Standard Time)" */
#define TXT_10H_HAWAII_ALEUTIAN_STANDARD_TIME    0xdb00u   /* "-10H (Hawaii-Aleutian Standard Time)" */
#define TXT_11H_DB25                             0xdb25u   /* "-11H" */
#define TXT_12H_DB2A                             0xdb2au   /* "-12H" */
#define TXT_BACK                                 0xdb2fu   /* "Back" */
#define TXT_AM                                   0xdb34u   /* "%d:%02d am" */
#define TXT_PM                                   0xdb3fu   /* "%d:%02d pm" */
#define TXT_DB4A                                 0xdb4au   /* "%d:%02d" */
#define TXT_UP_TO_DATE                           0xdb52u   /* "Up to Date" */
#define TXT_OK                                   0xe20cu   /* "OK:" */
#define TXT_COCOON                               0xe210u   /* "Cocoon" */
#define TXT_GOODBYE                              0xe217u   /* "Goodbye" */
#define TXT_V_DSD500                             0xe21fu   /* "\nV%d DSD500 \n\r" */
#define TXT_TPAD_0X_0X_0X                        0xe22fu   /* "TPAD:0x%02x,0x%02x,0x%02x \r\n" */
#define TXT_FONTLOCATION                         0xe24cu   /* "FontLocation=%d\r\n" */
#define TXT_SSD1305_INIT                         0xe25eu   /* "\nSSD1305_Init..." */
#define TXT_DONE                                 0xe26fu   /* "done\n\r" */
#define TXT_MAIN_LOOP                            0xe277u   /* "\nMain loop \n\r" */
#define TXT_MODULEINFO                           0xe286u   /* "ModuleInfo=%02d\r\n" */
#define TXT_PROTECTION_0X_0X                     0xe298u   /* "Protection=0x%02x,0x%02x \r\n" */
#define TXT_DRCPROTOCOL_INIT                     0xe2b4u   /* "\nDRCProtocol_Init\n\r" */
#define TXT_POWER_OFF                            0xe2c9u   /* "\r\npower off \n\r" */
#define TXT_NC_SLEEP_MODE                        0xe2e1u   /* "\r\nNC sleep mode \n\r" */
#define TXT_E2F5                                 0xe2f5u   /* "%d" */
#define TXT_KEY_SOURCE_E2F8                      0xe2f8u   /* "cneDeron/Source" */
#define TXT_KEY_STARVOLUME_E308                  0xe308u   /* "cneDeron/StarVolume" */
#define TXT_KEY_CURRENTVOLUME_E31C               0xe31cu   /* "cneDeron/CurrentVolume" */
#define TXT_KEY_CONTRAST_E333                    0xe333u   /* "cneDeron/Contrast" */
#define TXT_KEY_MAXVOL_E345                      0xe345u   /* "cneDeron/MaxVol" */
#define TXT_KEY_AUTOADJUST_E355                  0xe355u   /* "cneDeron/AutoAdjust" */
#define TXT_KEY_TIMEZONE_E369                    0xe369u   /* "cneDeron/TimeZone" */
#define TXT_KEY_SUMMERTIME_E37B                  0xe37bu   /* "cneDeron/SummerTime" */
#define TXT_KEY_LANGUAGE_E38F                    0xe38fu   /* "cneDeron/Language" */
#define TXT_KEY_FRIENDYNAME_E3A1                 0xe3a1u   /* "cneDeron/Friendyname" */
#define TXT_KEY_AUTOSTANDBY_E3B6                 0xe3b6u   /* "cneDeron/AutoStandby" */
#define TXT_KEY_NETWORKSETUP_E3CB                0xe3cbu   /* "cneDeron/NetworkSetup" */
#define TXT_KEY_LANGUAGESETUP_E3E1               0xe3e1u   /* "cneDeron/LanguageSetup" */
#define TXT_KEY_CLOCKSETUP_E3F8                  0xe3f8u   /* "cneDeron/ClockSetup" */
#define TXT_KEY_SOURCENAME1_E40C                 0xe40cu   /* "cneDeron/SourceName1" */
#define TXT_KEY_SOURCENAME2_E421                 0xe421u   /* "cneDeron/SourceName2" */
#define TXT_KEY_SOURCENAME3_E436                 0xe436u   /* "cneDeron/SourceName3" */
#define TXT_KEY_SOURCENAME4_E44B                 0xe44bu   /* "cneDeron/SourceName4" */
#define TXT_KEY_SOURCENAME5_E460                 0xe460u   /* "cneDeron/SourceName5" */
#define TXT_KEY_SOURCENAME6_E475                 0xe475u   /* "cneDeron/SourceName6" */
#define TXT_KEY_SOURCENAME10_E48A                0xe48au   /* "cneDeron/SourceName10" */
#define TXT_KEY_SOURCENAME11_E4A0                0xe4a0u   /* "cneDeron/SourceName11" */
#define TXT_NOW_STATUS_IS                        0xe4b6u   /* "now status is " */
#define TXT_ENTER_STANDBY_MODE                   0xe4c5u   /* "Enter Standby mode\n\r" */
#define TXT_EXIT_STANDBY_MODE                    0xe4dbu   /* "Exit Standby mode\n\r" */
#define TXT_RESUME_PLAYBACK                      0xe4f0u   /* "resume playback\r\n" */
#define TXT_IRADIO_AUTOPLAY                      0xe502u   /* "iRadio Autoplay\n\r" */
#define TXT_EXTERNAL_CONTROL_IS_NOT_ALLOWED      0xe515u   /* "\n External control is not allowed.... \r\n" */
#define TXT_STOP_IPOD                            0xe53eu   /* "stop ipod\r\n" */
#define TXT_STOP_DLNA                            0xe54au   /* "stop DLNA\r\n" */
#define TXT_EXTERNAL_CONTROL_IS_ALLOWED          0xe556u   /* "\n External control is allowed.... \r\n" */
#define TXT_TRIGGEREXTERNALMODE                  0xe57bu   /* "TriggerExternalMode.... \r\n" */
#define TXT_BC                                   0xe596u   /* "\r\nBC=" */
#define TXT_RESET_MCU                            0xe59cu   /* "\r\nReset MCU\r\n" */
#define TXT_MCU_BOOT                             0xe5aau   /* "\r\nMCU boot!\n\r" */
#define TXT_WAIT_FOR_RECEIVING_CNE_VALUES_SEC    0xe5b9u   /* "Wait for receiving CNE values..(%d sec)\r\n" */
#define TXT_CNE_TIMEOUT_RESET_SMSC_MODULE        0xe5e3u   /* "CNE timeout, reset SMSC module.\r\n" */
#define TXT_H_AUX                                0xe605u   /* "H-AUX" */
#define TXT_CONNECTION_DOWN_E60B                 0xe60bu   /* "\r\nConnection Down\r\n" */
#define TXT_LOUDNESS_ON_E61F                     0xe61fu   /* "\r\n Loudness on\r\n" */
#define TXT_LOUDNESS_OFF_E630                    0xe630u   /* "\r\n Loudness off\r\n" */
#define TXT_EXIT_FF_FR                           0xe642u   /* "exit FF/FR\r\n" */
#define TXT_FIVEMINTIMEOUT                       0xe64fu   /* "\n fiveminTimeout = %d----\r\n" */
#define TXT_SLEEP_MODE                           0xe66bu   /* "\nSleep Mode !!!!\r\n" */
#define TXT_IPOD_IS_NOT_PLAYING                  0xe67eu   /* "\n iPod is NOT playing \r\n" */
#define TXT_AUX_IN_DETECT_IS_ZERO                0xe697u   /* "\n aux-in detect is ZERO\r\n" */
#define TXT_TRIGGER_REAL_JBCONNECT               0xe6b1u   /* "........Trigger Real JBConnect ........\r\n" */
#define TXT_DLNA_STOP                            0xe6dbu   /* "\r\nDLNA stop\r\n" */
#define TXT_FORCE_POWER_OFF                      0xe6e9u   /* "\r\nForce Power off\n\r" */
#define TXT_AMP                                  0xe6feu   /* "AMP!!!\n\r" */
#define TXT_AMP_FAIL                             0xe708u   /* "\rAMP fail!\r\n" */
#define TXT_POWER8_FAIL                          0xe715u   /* "\r\nPower8 fail!\r\n" */
#define TXT_CHECK_FW                             0xe726u   /* "check FW\r\n" */
#define TXT_RESET_TOUCH_PAD                      0xe731u   /* "\nreset touch pad...\r\n" */
#define TXT_DO_NETWORK_RESET                     0xe747u   /* "\nDo network reset....\n\r" */
#define TXT_AMP_FAIL_E761                        0xe761u   /* "\r\nAMP fail!\r\n" */
#define TXT_POWER9_FAIL                          0xe76fu   /* "\r\nPower9 fail!\r\n" */
#define TXT_UART2_DATA_TIMEOUT_2_SEC             0xe780u   /* "UART2 data timeout. (2 sec)\r\n" */
#define TXT_ENTER_MENU                           0xe79eu   /* "Enter menu\r\n" */
#define TXT_ENTER_NETWORK_MENU                   0xe7abu   /* "Enter network menu\r\n" */
#define TXT_DHCP_ON_E7C0                         0xe7c0u   /* "DHCP: On" */
#define TXT_ENTER_MAXVOLUME_MENU                 0xe7c9u   /* "Enter maxvolume menu\r\n" */
#define TXT_ENTER_AUTOSTANDBY_MENU               0xe7e0u   /* "Enter Autostandby menu\r\n" */
#define TXT_ENTER_NETWORKCONTROL_MENU            0xe7f9u   /* "Enter NetworkControl menu\r\n" */
#define TXT_ENTER_WPS_MENU                       0xe81au   /* "Enter wps menu\r\n" */
#define TXT_OUT_MENU                             0xe82bu   /* "out menu\r\n" */
#define TXT_OFF                                  0xe836u   /* "OFF" */
#define TXT_CANCEL                               0xe83au   /* "cancel!!!!\r\n" */
#define TXT_ENTER_AUDYSSEY_TESTMODE              0xe847u   /* "Enter Audyssey_testmode\r\n" */
#define TXT_TEST_MODE_1                          0xe861u   /* "Test Mode 1" */
#define TXT_ENTER_NETLINK                        0xe86du   /* "Enter netLink\r\n" */
#define TXT_ENTER_WPS_BTN                        0xe882u   /* "Enter WPS_BTN\r\n" */
#define TXT_WPS                                  0xe892u   /* "WPS" */
#define TXT_PBC                                  0xe896u   /* "PBC" */
#define TXT_WPSBTNSTATE                          0xe89au   /* "WPSBtnState=" */
#define TXT_ENTER_FACTORY_RESET_MENU             0xe8a7u   /* "Enter Factory reset menu\r\n" */
#define TXT_ENTER_LANGUAGE_MENU                  0xe8c2u   /* "Enter Language menu\r\n" */
#define TXT_ENTER_FIRMWAREUPDATE                 0xe8d8u   /* "Enter FirmwareUpdate\r\n" */
#define TXT_ENTER_FIRMWAREUPDATE_START           0xe8efu   /* "Enter FirmwareUpdate Start\r\n" */
#define TXT_DPMS_ENTERBSL_E90C                   0xe90cu   /* "DPMS_EnterBSL\n\r" */
#define TXT_DPMS_LOGIN                           0xe91cu   /* "DPMS_Login\n\r" */
#define TXT_DPMS_GETADSPINFO                     0xe929u   /* "DPMS_GetADSPInfo\n\r" */
#define TXT_DPMS_GETMODULEINFO                   0xe93cu   /* "DPMS_GetModuleInfo\n\r" */
#define TXT_GETMCU                               0xe951u   /* "\r\ngetMCU\n\r" */
#define TXT_LOGIN_FAILED_0                       0xe95cu   /* "Login failed:0%x " */
#define TXT_SERVER_IS_BUSY_0                     0xe96eu   /* "Server is busy:0%x " */
#define TXT_CONNECTION_FAIL_0                    0xe982u   /* "Connection fail:0%x " */
#define TXT_WAIT_FOR_REBOOT                      0xe997u   /* "Wait for reboot..." */
#define TXT_CRLF_E9AA                            0xe9aau   /* "\r\n" */
#define TXT_DSP_DOWNLOAD                         0xe9adu   /* "DSP:Download\n\r" */
#define TXT_EIMG_DOWNLOAD                        0xe9bcu   /* "EIMG:Download\n\r" */
#define TXT_SYSTEM_DOWNLOAD                      0xe9ccu   /* "System:Download\n\r" */
#define TXT_FSF                                  0xe9deu   /* "FSF=%d\n\r" */
#define TXT_UPDATING_COMPLETE                    0xe9e7u   /* "Updating Complete" */
#define TXT_DPMS_STARTMODULEUPDATE               0xe9f9u   /* "DPMS_StartModuleUpdate\n\r" */
#define TXT_DPMS_STARTUARTDOWNLOAD               0xea12u   /* "DPMS_StartUARTDownload\n\r" */
#define TXT_DLI                                  0xea2bu   /* "DLi\n\r" */
#define TXT_GETADSP                              0xea31u   /* "\r\ngetADSP\n\r" */
#define TXT_GETBCO                               0xea3du   /* "\r\ngetBCO\n\r" */
#define TXT_VERSION_EA48                         0xea48u   /* "Version" */
#define TXT_DSD501                               0xea50u   /* "DSD501/" */
#define TXT_CN                                   0xea58u   /* "CN" */
#define TXT_NA                                   0xea5bu   /* "NA" */
#define TXT_JP                                   0xea5eu   /* "JP" */
#define TXT_EU                                   0xea61u   /* "EU" */
#define TXT_B                                    0xea64u   /* " B" */
#define TXT_W                                    0xea67u   /* " W" */
#define TXT_SYS                                  0xea6au   /* "Sys:%d.%d" */
#define TXT_SYS_BL                               0xea74u   /* "Sys(BL):%d.%d" */
#define TXT_DSP_0                                0xea82u   /* "DSP:%2x.0%x" */
#define TXT_DSP                                  0xea8eu   /* "DSP:%2x.%x" */
#define TXT_NET_BL                               0xea99u   /* "Net(BL):" */
#define TXT_NET_IMG                              0xeaa2u   /* "Net(IMG):" */
#define TXT_DETECT_PROTECTION                    0xeaacu   /* "Detect Protection" */
#define TXT_NO_PROTECT                           0xeabeu   /* "No Protect" */
#define TXT_OVER_CURRENT                         0xeac9u   /* "Over-Current" */
#define TXT_THERMAL                              0xead6u   /* "Thermal" */
#define TXT_FACTORY_RESET                        0xeadeu   /* "Factory Reset" */
#define TXT_DPMS_MODE                            0xeaecu   /* "DPMS Mode" */
#define TXT_DEVELOP_MODE                         0xeaf6u   /* "Develop Mode" */
#define TXT_MSG_WIFISHARING                      0xeb03u   /* "Msg_WifiSharing\r\n" */
#define TXT_INITIALIZING_AD83586                 0xf042u   /* "Initializing AD83586..." */
#define TXT_AMP1                                 0xf05au   /* "AMP1..." */
#define TXT_AMP2_DONE                            0xf062u   /* "AMP2...done\r\n" */
#define TXT_INITIALIZING_AMP_EQ                  0xf070u   /* "Initializing AMP EQ..." */
#define TXT_DONE_F087                            0xf087u   /* "...done\r\n" */
#define TXT_I2C1_ERROR                           0xf091u   /* "i2c1 error!\r\n" */
#define TXT_I2C_ERROR                            0xf09fu   /* "i2c error!\r\n" */
#define TXT_I2C_R_ERROR                          0xf0acu   /* "i2c r error!\r\n" */
#define TXT_VOL_F0BB                             0xf0bbu   /* "vol=%d" */
#define TXT_AMP_ZERODETECTION_MUTE               0xf0c2u   /* "\r\nAMP_ZeroDetection_Mute()\r\n" */
#define TXT_AMP_ZERODETECTION_UNMUTE             0xf0dfu   /* "\r\nAMP_ZeroDetection_unMute()\r\n" */
#define TXT_DATA_LENGTH                          0xf0feu   /* "Data Length : %d\n\r" */
#define TXT_DATA_INDEX                           0xf111u   /* "Data Index : %d\n\r" */
#define TXT_DSP_MIN                              0xf123u   /* "DSP : %d%% %dmin\n\r" */
#define TXT_SYS_MIN                              0xf136u   /* "Sys : %d%% %dmin\n\r" */
#define TXT_DATA_TYPE_0X_02X                     0xf149u   /* "Data Type: 0x%02X\n\r" */
#define TXT_UART2_TIMEOUT_ASK_SMSC_TO_RESEND_PAC 0xf15du   /* "UART2 timeout, ask SMSC to resend packet.\r\n" */
#define TXT_DOWNLOAD_COMPLETED                   0xf189u   /* "Download completed!!\n\r" */
#define TXT_DSP_CHECK_OK                         0xf1a0u   /* "DSP:Check OK" */
#define TXT_EIMG_CHECK_OK                        0xf1adu   /* "EIMG:Check OK" */
#define TXT_0X26_FOR_APP_GOTO_BL2_F1BB           0xf1bbu   /* "0x26 for APP goto BL2\r\n" */
#define TXT_CHECKSUM_NOT_MATCH_DOWNLOAD_PACKET_A 0xf1d3u   /* "Checksum not match, download packet %d again!!\n\r" */
#define TXT_OSC_REACHED_THE_MAX_VALUE_FAILED     0xf204u   /* "OSC reached the max value, failed." */
#define TXT_DO_COMPENSATION_BY_TUNING_OSC_AND_TR 0xf227u   /* "Do compensation by tuning OSC and try again(#%d)\r\n" */
#define TXT_FINE_TUNED_OSC_TO                    0xf25au   /* "Fine tuned OSC to: %d\r\n" */
#define TXT_DOWNLOAD_PACKET_FAILED_FOR_TIMES_STO 0xf272u   /* "Download packet %d failed for %d times, stop download!!!\n\r" */
#define TXT_L_DA                                 0xf2adu   /* "L,D%dA\n\r" */
#define TXT_MCU_CMD                              0xf2b6u   /* "MCU Cmd > " */
#define TXT_PROCESS_CMD                          0xf2c1u   /* "Process Cmd : %s \n\r" */
#define TXT_DPMS_ENTERBSL_F2D7                   0xf2d7u   /* "DPMS_EnterBSL\n\r" */
#define TXT_DPMS_LOGIN_F2E9                      0xf2e9u   /* "DPMS_Login\n\r" */
#define TXT_DPMS_GETALLINFO                      0xf2f8u   /* "DPMS_GetAllInfo\n\r" */
#define TXT_31                                   0xf30au   /* "31" */
#define TXT_DPMS_GETMAININFO                     0xf30du   /* "DPMS_GetMainInfo\n\r" */
#define TXT_32                                   0xf320u   /* "32" */
#define TXT_DPMS_GETADSPINFO_F323                0xf323u   /* "DPMS_GetADSPInfo\n\r" */
#define TXT_33                                   0xf336u   /* "33" */
#define TXT_DPMS_GETMODULEINFO_F339              0xf339u   /* "DPMS_GetModuleInfo\n\r" */
#define TXT_DPMS_DOWNLOADUPDATEDATA              0xf350u   /* "DPMS_DownloadUpdateData\n\r" */
#define TXT_DPMS_STARTMODULEUPDATE_F36C          0xf36cu   /* "DPMS_StartModuleUpdate\n\r" */
#define TXT_DPMS_STARTUARTDOWNLOAD_F387          0xf387u   /* "DPMS_StartUARTDownload\n\r" */
#define TXT_DPMS_VERIFYMCU                       0xf3a2u   /* "DPMS_VerifyMCU\n\r" */
#define TXT_DBG_MSG_ON                           0xf3b3u   /* "dbg_msg_on" */
#define TXT_DBG_MSG_ON_F3BE                      0xf3beu   /* "dbg_msg_on\n\r" */
#define TXT_DBG_MSG_OFF                          0xf3cbu   /* "dbg_msg_off" */
#define TXT_DBG_MSG_OFF_F3D7                     0xf3d7u   /* "dbg_msg_off\n\r" */
#define TXT_UNMUTE                               0xf3e5u   /* "unmute" */
#define TXT_MUTE                                 0xf3ecu   /* "mute" */
#define TXT_MM                                   0xf3f1u   /* "mm" */
#define TXT_PLAY                                 0xf3f4u   /* "play" */
#define TXT_PLAY_F3F9                            0xf3f9u   /* "play\r\n" */
#define TXT_PAUSE_F400                           0xf400u   /* "pause" */
#define TXT_PAUSE_F406                           0xf406u   /* "pause\r\n" */
#define TXT_GO_SLEEP                             0xf40eu   /* "go_sleep" */
#define TXT_GO_SLEEP_F417                        0xf417u   /* "go_sleep\r\n" */
#define TXT_RESET                                0xf422u   /* "reset" */
#define TXT_RESET_F428                           0xf428u   /* "reset\r\n" */
#define TXT_CHECKFIRMWARE                        0xf430u   /* "checkfirmware" */
#define TXT_CHECKFIRMWARE_F43E                   0xf43eu   /* "checkfirmware\r\n" */
#define TXT_SR                                   0xf44eu   /* "sr" */
#define TXT_SR_F451                              0xf451u   /* "SR\r\n" */
#define TXT_SETSOUNDVOLUME                       0xf456u   /* "\n setSoundVolume...\r\n" */
#define TXT_IPOD_SOURCE                          0xf46cu   /* "\niPod Source !!!!\r\n" */
#define TXT_SEQUENCE                             0xf480u   /* "sequence.... \r\n" */
#define TXT_PRIORITY                             0xf490u   /* "\npriority.... \r\n" */
#define TXT_AUX_IN_SOURCE                        0xf4a1u   /* "\nAux-in Source !!!!\r\n" */
#define TXT_AIRPLAY_SOURCE                       0xf4b7u   /* "\nAirplay Source !!!!\r\n" */
#define TXT_END_COLOR                            0xf4ceu   /* "\n End Color\r\n" */
#define TXT_SLEEP_MODE_IPODPLAYSTATUS_1          0xf4dcu   /* "\n Sleep mode :: ipodPlayStatus == 1...\n\r" */
#define TXT_SLEEP_MODE_IPODPLAYSTATUS_0          0xf507u   /* "\n Sleep mode :: ipodPlayStatus == 0...\n\r" */
#define TXT_SLEEP_MODE_F532                      0xf532u   /* "\n Sleep mode!!!...\n\r" */
#define TXT_STANDBY_MODE                         0xf549u   /* "\n Standby mode!!...\n\r" */
#define TXT_SETDEVICEON                          0xf561u   /* "\nsetDeviceOn....\n\r" */
#define TXT_TURN_UNIT_ON_FROM_SLEEP_MODE         0xf576u   /* "\nTurn unit on from Sleep mode....\n\r" */
#define TXT_TURN_UNIT_ON_FROM_SLEEP_MODE_AND_TOG 0xf59cu   /* "Turn unit on from Sleep mode and Toggle Source....\n\r" */
#define TXT_DOCK_ON_FROM_IPOD_SLEEP_MODE         0xf5d3u   /* "Dock on from ipod Sleep mode ....\n\r" */
#define TXT_TURN_UNIT_ON_FROM_STAND_BY_MODE      0xf5f9u   /* "\nTurn unit on from Stand-by mode....\n\r" */
#define TXT_C4                                   0xf622u   /* "  -->C4\r\n" */
#define TXT_TSC_0X_0X                            0xf62cu   /* "\r\nTSC...(0x%02x -> 0x%02x)\r\n" */
#define TXT_USB_COMMUNICATION_LINE_IS_SWITCHED_T 0xf649u   /* "\nUSB communication line is switched to Dock\r\n" */
#define TXT_USB_COMMUNICATION_LINE_IS_SWITCHED_T_F677 0xf677u   /* "\nUSB communication line is switched to USB\r\n" */
#define TXT_DELAY_IPOD_DETECTION_20S             0xf6a4u   /* "\nDelay iPod detection (20s).\r\n" */
#define TXT_STATUS_BLOCK                         0xf6c3u   /* "\r\nstatus block\r\n" */
#define TXT_STATUS_OPEN                          0xf6d4u   /* "\r\nstatus open\r\n" */
#define TXT_TOGGLE_FROM_AIRPLAY                  0xf6e4u   /* "\n Toggle from Airplay \r\n" */
#define TXT_TOGGLE_FROM_IPOD                     0xf6fdu   /* "\n Toggle from iPod \r\n" */
#define TXT_SET_IPODFLAG_800                     0xf713u   /* "\n set iPodFlag=800 \r\n" */
#define TXT_WIFIFWIDVER_RESET                    0xf729u   /* "WifiFwIdVer Reset.... \r\n" */
#define TXT_CRLF_F742                            0xf742u   /* "\r\n" */
#define TXT_TPAD_0X                              0xf746u   /* "TPAD>: 0x%02x \r\n" */
#define TXT_LSCOUNTER                            0xf757u   /* "LsCounter=%d \n\r" */
#define TXT_MENU                                 0xf767u   /* "\n Menu..\n\r" */
#define TXT_PIN                                  0xf79eu   /* "PIN" */
#define TXT_OFF1_OFF2_OFF3                       0xf7a2u   /* "off1=%d off2=%d off3=%d \n " */
#define TXT_F7BD                                 0xf7bdu   /* "%d" */
#define TXT_KEY_LANGUAGESETUP_F7C0               0xf7c0u   /* "cneDeron/LanguageSetup" */
#define TXT_DPMS_ENTERBSL_F7D7                   0xf7d7u   /* "DPMS_EnterBSL\n\r" */
#define TXT_WAIT_FOR_REBOOT_F7E7                 0xf7e7u   /* "Wait for reboot..." */
#define TXT_BTNPUSHHANDLER                       0xf7fau   /* "\nBtnPushHandler...\n\r" */
#define TXT_STANDBY                              0xf811u   /* "\n standby\n\r" */
#define TXT_VOL                                  0xf81fu   /* "vol=%d" */
#define TXT_MODE_SELECT                          0xf826u   /* "\n mode select..\n\r" */
#define TXT_VOLUME_UP                            0xf83au   /* "\n Volume Up..\n\r" */
#define TXT_VOLUME_DOWN                          0xf84cu   /* "\n Volume Down..\n\r" */
#define TXT_PLAY_PAUSE_F860                      0xf860u   /* "\n Play/Pause..\n\r" */
#define TXT_WPS_ON                               0xf873u   /* "\n WPS_on..\n\r" */
#define TXT_JB_ON                                0xf882u   /* "\n JB_on..\n\r" */
#define TXT_72_0XDA_0X00                         0xf890u   /* "\n(72,0xda,0x00) \n\r" */
#define TXT_AUDYSSEY_BUTTOM                      0xf8a5u   /* "\n Audyssey_buttom..\n\r" */
#define TXT_TEST_BUTTOM                          0xf8bdu   /* "\n test_buttom..\n\r" */
#define TXT_CLEAR_RECORD                         0xf8d1u   /* "Clear Record" */
#define TXT_PROTECTION_0X_0X_F8DE                0xf8deu   /* "Protection=0x%02x,0x%02x \r\n" */
#define TXT_HOLD_WPS_NETLINK                     0xf8fau   /* "\n Hold WPS+NetLink...\n\r" */
#define TXT_TELNETCOUNTER                        0xf914u   /* "TelnetCounter=%d \n\r" */
#define TXT_TELNET_F928                          0xf928u   /* "TELNET" */
#define TXT_COMMUNICATIONSETTINGS_SHELL_F92F     0xf92fu   /* "CommunicationSettings/Shell" */
#define TXT_HEATRUN_B                            0xf94bu   /* "\n Heatrun B...\n\r" */
#define TXT_HEATRUN_COUNTER                      0xf95eu   /* "Heatrun_Counter=%d \n\r" */
#define TXT_H_TEST_BUTTOM                        0xf974u   /* "\n h test_buttom..\n\r" */
#define TXT_HOLD_NETLINK                         0xf98au   /* "\n Hold NetLink...\n\r" */
#define TXT_HOLD_MODESELECT                      0xf9a0u   /* "\n Hold ModeSelect...\n\r" */
#define TXT_BTNEXTANDHOLDHANDLER                 0xf9b9u   /* "BtnExtandHoldHandler ...\n\r" */
#define TXT_INITIALIZE_ADSP21489                 0xf9d6u   /* "\r\ninitialize ADSP21489...\r\n" */
#define TXT_DONE_F9F2                            0xf9f2u   /* "done\r\n" */
#define TXT_TEST_MODE_1_F9F9                     0xf9f9u   /* "\r\ntest mode 1 \r\n" */
#define TXT_TEST_MODE_2                          0xfa0au   /* "\r\ntest mode 2 \r\n" */
#define TXT_TEST_MODE_3                          0xfa1bu   /* "\r\ntest mode 3 \r\n" */
#define TXT_TEST_MODE_4                          0xfa2cu   /* "\r\ntest mode 4 \r\n" */
#define TXT_INITIALIZE_ADSP21489_IN_FLASH_RE_WRI 0xfa3du   /* "initialize ADSP21489 in flash re-write mode...\r\n" */
#define TXT_VERSION_INFORMATION_0X_04X_04X_04X_0 0xfa6eu   /* "\nVersion information : 0x%04X %04X %04X %04X" */
#define TXT_2X                                   0xfa9bu   /* "%2X" */
#define TXT_X                                    0xfa9fu   /* "%X" */
#define TXT_ADSP_BOOTUP_FAIL                     0xfaa2u   /* "\r\nADSP BOOTUP Fail\r\n" */
#define TXT_FLASH_ERASE                          0xfab7u   /* "flash erase...\r\n" */
#define TXT_FINISH                               0xfac8u   /* "finish\r\n" */
#define TXT_POWER_ON                             0xfad2u   /* "\r\npower on...\r\n" */
#define TXT_STANDBY_FAE2                         0xfae2u   /* "\n standby\n\r" */
#define TXT_IR_SOURCE                            0xfaf0u   /* "IR_SOURCE\r\n" */
#define TXT_IR_VOLUME_UP                         0xfafcu   /* "\r\nIR_VOLUME_UP\r\n" */
#define TXT_IR_PREVIOUS                          0xfb0du   /* "\r\nIR_Previous\r\n" */
#define TXT_IR_NEXT                              0xfb1du   /* "\r\nIR_Next\r\n" */
#define TXT_IR_VOLUME_DN                         0xfb29u   /* "\r\nIR_VOLUME_DN\r\n" */
#define TXT_IR_LIGHT                             0xfb3au   /* "\r\nIR_LIGHT\r\n" */
#define TXT_BBC_RADIO_2                          0xfb47u   /* "BBC Radio 2" */
#define TXT_HTTP_WWW_BBC_CO_UK_RADIO_LISTEN_LIVE 0xfb53u   /* "http://www.bbc.co.uk/radio/listen/live/r2.asx" */
#define TXT_IR_MUTE                              0xfb81u   /* "\r\nIR_MUTE\r\n" */
#define TXT_IR_ONSTANDBY                         0xfb8du   /* "\r\nIR_ONSTANDBY\r\n" */
#define TXT_SEND_REG_226                         0xfb9eu   /* "\r\nsend reg_226\r\n" */
#define TXT_VCOUNTER                             0xfbafu   /* "Vcounter=" */
#define TXT_FF_FBB9                              0xfbb9u   /* "\r\nFF\r\n" */
#define TXT_FR_FBC0                              0xfbc0u   /* "\r\nFR\r\n" */
#define TXT_WRITE_TIMEOUT_1                      0xfbc8u   /* "Write timeout _1!!\n\r" */
#define TXT_ERASE_ADDRESS_0X_04X_04X             0xfbddu   /* "Erase Address 0x%04X%04X!!\n\r" */
#define TXT_WRITE_TIMEOUT_2                      0xfbfau   /* "Write timeout _2!!\n\r" */
#define TXT_VERIFY_ADDRESS_0X_04X_04X            0xfc0fu   /* "\n\rVerify address: 0x%04X%04X !!" */
#define TXT_ADDRESS_0X_04X_04X_IS_DIFFERENT_0X_0 0xfc2fu   /* "\n\rAddress 0x%04X%04X is different [0x%02X, 0x%02X]!!" */
#define TXT_VERIFID_OK_CHECKSUM_0X_04X_04X       0xfc64u   /* "---Verifid OK (checksum 0x%04X%04X)!!\n\r" */
#define TXT_000300080000                         0xfc8cu   /* "000300080000" */
#define TXT_NHTZDMXZ                             0xfc99u   /* "nhtzdmxZ" */
#define TXT_ID                                   0xfca2u   /* "id" */
#define TXT_NAME                                 0xfca5u   /* "name" */
#define TXT_VERSION                              0xfcaau   /* "version" */
#define TXT_FIRMWARE_URL                         0xfcb2u   /* "firmware_url" */
#define TXT_CHECKSUM                             0xfcbfu   /* "checksum" */
#define TXT_HEAD_ADDR                            0xfcc8u   /* "head_addr" */
#define TXT_START_ADDR                           0xfcd2u   /* "start_addr" */
#define TXT_END_ADDR                             0xfcddu   /* "end_addr" */
#define TXT_CHECK_ADDR                           0xfce6u   /* "check_addr" */
#define TXT_ERROR_CODE                           0xfcf1u   /* "error_code" */
#define TXT_UPDATE_LIST                          0xfcfcu   /* "update_list" */
#define TXT_WRITE_PID                            0xfd08u   /* "Write PID(%d), [%s]\n\r" */
#define TXT_WRITE_PPW                            0xfd1eu   /* "Write PPW(%d), [%s]\n\r" */
#define TXT_WRITE_URL                            0xfd34u   /* "Write URL(%d), [%s]\n\r" */
#define TXT_ENTER_CLOCK_MENU                     0xfd4au   /* "Enter clock menu\r\n" */
#define TXT_GET_RTC_TIME                         0xfd5du   /* "\r\nget RTC time: %d: %d\r\n" */
#define TXT_UART2_STATUS_TRIGGER_1_TIMMER        0xfd76u   /* "_UART2_Status_Trigger = 1(timmer)\r\n" */
#define TXT_STARTING                             0xfd9au   /* "Starting...( %d" */
#define TXT_STARTING_FDAA                        0xfdaau   /* "Starting...(%d" */
#define WTXT_GOODBYE                             0x812cu
#define WTXT_SETTINGS                            0x8230u
#define WTXT_LANGUAGE                            0x8348u
#define WTXT_NETWORK_INFO                        0x8578u
#define WTXT_WPS_PIN                             0x86f4u
#define WTXT_FIRMWARE_UPDATE                     0x87bcu
#define WTXT_FACTORY_RESET                       0x8988u
#define WTXT_EXIT                                0x8c1cu
#define WTXT_BACK                                0x8ce4u
#define WTXT_CHECK_FOR_UPDATE                    0x8d98u
#define WTXT_CANCEL                              0x90ccu
#define WTXT_AUTO_STANDBY_ON                     0x957cu
#define WTXT_AUTO_STANDBY_OFF                    0x95c2u
#define WTXT_NETWORK_CONTROL_ON                  0x9af4u
#define WTXT_NETWORK_CONTROL_OFF                 0x9b4au
#define WTXT_NETWORK_ALWAYS_ON                   0xa1acu
#define WTXT_NETWORK_OFF_IN_STANDBY              0xa4ccu
#define WTXT_ON                                  0xa918u
#define WTXT_OFF                                 0xa9ccu
#define WTXT_USE_AND_TO_NAVIGATE                 0xaabcu
#define WTXT_TO_SELECT                           0xae54u
#define WTXT_NOT_SUPPORTED                       0xb1c4u
#define WTXT_CONNECTION_DOWN                     0xb32cu
#define WTXT_NO_NETWORK_CONNECTION               0xb50cu
#define WTXT_EMPTY                               0xb73cu
#define WTXT_LOADING                             0xb818u
#define WTXT_CONNECTED                           0xb908u
#define WTXT_CONNECTION_FAILED                   0xba0cu

#endif
