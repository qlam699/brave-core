/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/tabs/public/domain_tab_group_controller.h"

#include <optional>
#include <string_view>

#include "brave/browser/ui/tabs/brave_tab_prefs.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/test/base/in_process_browser_test.h"
#include "chrome/test/base/ui_test_utils.h"
#include "components/prefs/pref_service.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "net/dns/mock_host_resolver.h"
#include "net/test/embedded_test_server/embedded_test_server.h"
#include "ui/base/window_open_disposition.h"
#include "url/gurl.h"

class DomainTabGroupControllerBrowserTest : public InProcessBrowserTest {
 public:
  void SetUpOnMainThread() override {
    InProcessBrowserTest::SetUpOnMainThread();
    host_resolver()->AddRule("*", "127.0.0.1");
    ASSERT_TRUE(embedded_test_server()->Start());
    ASSERT_TRUE(controller());
  }

 protected:
  TabStripModel* model() { return browser()->tab_strip_model(); }

  DomainTabGroupController* controller() {
    return DomainTabGroupController::From(browser());
  }

  GURL GetURL(std::string_view host) {
    return embedded_test_server()->GetURL(host, "/title1.html");
  }

  // Opens `host` in a new foreground tab and runs a grouping pass. Returns the
  // new tab.
  tabs::TabInterface* AddTab(std::string_view host) {
    EXPECT_TRUE(ui_test_utils::NavigateToURLWithDisposition(
        browser(), GetURL(host), WindowOpenDisposition::NEW_FOREGROUND_TAB,
        ui_test_utils::BROWSER_TEST_WAIT_FOR_LOAD_STOP));
    tabs::TabInterface* tab = model()->GetActiveTab();
    controller()->RegroupForTesting();
    return tab;
  }

  void Navigate(tabs::TabInterface* tab, std::string_view host) {
    content::WebContents* contents = tab->GetContents();
    EXPECT_TRUE(content::NavigateToURL(contents, GetURL(host)));
    controller()->RegroupForTesting();
  }

  std::u16string GetTitle(const tab_groups::TabGroupId& group) {
    return model()->group_model()->GetTabGroup(group)->visual_data()->title();
  }
};

IN_PROC_BROWSER_TEST_F(DomainTabGroupControllerBrowserTest, GroupingDomain) {
  EXPECT_EQ("google.com", DomainTabGroupController::GetGroupingDomain(
                              GURL("https://mail.google.com/inbox")));
  EXPECT_EQ("google.co.uk", DomainTabGroupController::GetGroupingDomain(
                                GURL("https://www.google.co.uk/")));
  EXPECT_EQ("127.0.0.1", DomainTabGroupController::GetGroupingDomain(
                             GURL("http://127.0.0.1:8080/")));
  EXPECT_EQ("localhost", DomainTabGroupController::GetGroupingDomain(
                             GURL("http://localhost/")));
  EXPECT_EQ("", DomainTabGroupController::GetGroupingDomain(
                    GURL("chrome://newtab/")));
  EXPECT_EQ("", DomainTabGroupController::GetGroupingDomain(
                    GURL("file:///C:/page.html")));
}

IN_PROC_BROWSER_TEST_F(DomainTabGroupControllerBrowserTest,
                       GroupsTabsOfTheSameSite) {
  tabs::TabInterface* a = AddTab("a.com");
  EXPECT_FALSE(a->GetGroup());

  tabs::TabInterface* b = AddTab("b.com");
  tabs::TabInterface* sub_a = AddTab("sub.a.com");

  ASSERT_TRUE(a->GetGroup());
  EXPECT_EQ(a->GetGroup(), sub_a->GetGroup());
  EXPECT_TRUE(controller()->IsAutoGroup(*a->GetGroup()));
  EXPECT_EQ(u"a.com", GetTitle(*a->GetGroup()));
  EXPECT_FALSE(b->GetGroup());
}

IN_PROC_BROWSER_TEST_F(DomainTabGroupControllerBrowserTest,
                       NavigatingMovesTabToItsNewSite) {
  tabs::TabInterface* a1 = AddTab("a.com");
  tabs::TabInterface* a2 = AddTab("a.com");
  tabs::TabInterface* b = AddTab("b.com");
  ASSERT_TRUE(a1->GetGroup());
  EXPECT_FALSE(b->GetGroup());

  Navigate(a2, "b.com");

  ASSERT_TRUE(b->GetGroup());
  EXPECT_EQ(b->GetGroup(), a2->GetGroup());
  EXPECT_EQ(u"b.com", GetTitle(*b->GetGroup()));
  // A single tab is never grouped.
  EXPECT_FALSE(a1->GetGroup());
}

IN_PROC_BROWSER_TEST_F(DomainTabGroupControllerBrowserTest,
                       TabTheUserUngroupedStaysUngrouped) {
  tabs::TabInterface* a1 = AddTab("a.com");
  tabs::TabInterface* a2 = AddTab("a.com");
  tabs::TabInterface* a3 = AddTab("a.com");
  ASSERT_TRUE(a1->GetGroup());

  model()->RemoveFromGroup({a3->GetHandle()});
  controller()->RegroupForTesting();

  EXPECT_FALSE(a3->GetGroup());
  EXPECT_TRUE(a1->GetGroup());
  EXPECT_EQ(a1->GetGroup(), a2->GetGroup());
}

IN_PROC_BROWSER_TEST_F(DomainTabGroupControllerBrowserTest,
                       LeavesUserGroupsAlone) {
  tabs::TabInterface* a1 = AddTab("a.com");
  const tab_groups::TabGroupId user_group =
      model()->AddToNewGroup({a1->GetHandle()});
  tabs::TabInterface* a2 = AddTab("a.com");

  EXPECT_FALSE(controller()->IsAutoGroup(user_group));
  EXPECT_EQ(user_group, a1->GetGroup());
  EXPECT_EQ(1, model()->group_model()->GetTabGroup(user_group)->tab_count());
  EXPECT_FALSE(a2->GetGroup());
}

IN_PROC_BROWSER_TEST_F(DomainTabGroupControllerBrowserTest,
                       DoesNothingWhenDisabled) {
  browser()->profile()->GetPrefs()->SetBoolean(
      brave_tabs::kAutoGroupTabsByDomain, false);
  tabs::TabInterface* a1 = AddTab("a.com");
  tabs::TabInterface* a2 = AddTab("a.com");
  EXPECT_FALSE(a1->GetGroup());
  EXPECT_FALSE(a2->GetGroup());

  browser()->profile()->GetPrefs()->SetBoolean(
      brave_tabs::kAutoGroupTabsByDomain, true);
  controller()->RegroupForTesting();
  ASSERT_TRUE(a1->GetGroup());
  EXPECT_EQ(a1->GetGroup(), a2->GetGroup());
}
