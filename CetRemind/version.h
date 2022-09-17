#ifndef VERSION_H
#define VERSION_H

/* 是否为正式版 */
#define IS_RELEASE_VERSION     ( 1 )

/* 图标 */
#define PRODUCT_ICON           "images/favorite.ico"

/* 文件版本 */
#define FILE_VERSION           1,0,3
#define FILE_VERSION_STR       "1.0.3"

/* 补丁包版本号 */
#define PATCH_VERSION          "9171"

#if (IS_RELEASE_VERSION > 0)
#define VERSION_TIP            " (2022-09-17)"
#define CET_VERSION            FILE_VERSION_STR
#else
#define VERSION_TIP            " (2022-09-17) Patch-" PATCH_VERSION
#define CET_VERSION            FILE_VERSION_STR "." PATCH_VERSION
#endif

/* 产品版本 */
#define PRODUCT_VERSION        FILE_VERSION
#define PRODUCT_VERSION_STR    FILE_VERSION_STR
#define COMPANY_NAME           "CetXiyuan"
#define INTERNAL_NAME          "CetRemind.exe"

/* 文件描述 */
#define FILE_DESCRIPTION       "CetRemind based on Qt 5.9.9 (MinGW, 32 bit)"

/* 版权 */
#define LEGAL_COPYRIGHT        "Copyright 2008-2031 The CetXiyuan Ltd. All rights reserved."

/* 原始文件名 */
#define ORIGINAL_FILE_NAME     "CetRemind.exe"

/* 产品名称 */
#define PRODUCT_NAME           "CetRemind103"

/* 域名 */
#define ORGANIZATION_DOMAIN    "https://www.cetxiyuan.com/"

#endif // VERSION_H
