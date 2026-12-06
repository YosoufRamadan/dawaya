import XCTest

// Presses the buttons the system shows during the iPhone demo (scripts/demo-ios.sh).
// Lines starting with "dawaya:" go to the simulator's log, where the demo script reads them.
final class DemoDriver: XCTestCase {
    let dawaya = XCUIApplication(bundleIdentifier: "com.medreminder.app")
    let springboard = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    let safari = XCUIApplication(bundleIdentifier: "com.apple.mobilesafari")

    // Opens دوايا once and answers "Allow" to "دوايا Would Like to Send You Notifications".
    func testAllowNotifications() {
        dawaya.launch()
        let allow = springboard.alerts.buttons["Allow"]
        XCTAssertTrue(allow.waitForExistence(timeout: 60), "the notification question never showed")
        allow.tap()
        sleep(2)
        dawaya.terminate()
    }

    // Like a person who got the list on WhatsApp: opens the link (environment DEMO_LINK) in
    // Safari, taps «ضيفها في دوايا» on the page, then "Open" when iPhone asks.
    // If the tap does nothing (seen on the simulator), opens the address that button leads to
    // (DEMO_APP_LINK, "dawaya://import?l=...") the way iPhone would, and says so in the log.
    func testOpenSharedLink() throws {
        let env = ProcessInfo.processInfo.environment
        let link = try XCTUnwrap(URL(string: env["DEMO_LINK"] ?? ""), "no DEMO_LINK")
        let appLink = try XCTUnwrap(URL(string: env["DEMO_APP_LINK"] ?? ""), "no DEMO_APP_LINK")
        XCUIDevice.shared.system.open(link)
        XCTAssertTrue(safari.wait(for: .runningForeground, timeout: 30), "Safari didn't open")

        let add = safari.links["ضيفها في دوايا"]
        XCTAssertTrue(add.waitForExistence(timeout: 60), "the page didn't show the list")
        NSLog("dawaya: the link page shows the list")
        sleep(3)   // let the video show the page
        add.tap()

        if openApp(within: 12) {
            NSLog("dawaya: the page's button opened the app")
        } else {
            NSLog("dawaya: the page's button did nothing; opening its dawaya:// address directly")
            XCUIDevice.shared.system.open(appLink)
            _ = openApp(within: 20)
        }
        guard dawaya.wait(for: .runningForeground, timeout: 10) else {
            XCTFail("دوايا didn't open")
            return
        }
        NSLog("dawaya: the link opened the app")

        let added = dawaya.staticTexts.matching(NSPredicate(format: "label CONTAINS %@", "اتضاف")).firstMatch
        if added.waitForExistence(timeout: 15) {
            NSLog("dawaya: the app says the list was added")
        } else {
            NSLog("dawaya: could not read the app's screen")
        }
        sleep(4)
    }

    // Answers "Open in “دوايا”?" (from Safari or from the system, depending on the iOS version)
    // and waits for دوايا to come to the front.
    private func openApp(within seconds: TimeInterval) -> Bool {
        let isOpen = NSPredicate(format: "label ==[c] 'Open' OR label ==[c] 'فتح'")
        let open = [safari, springboard].map { $0.descendants(matching: .any).matching(isOpen).firstMatch }
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if dawaya.state == .runningForeground {
                return true
            }
            if let button = open.first(where: { $0.exists }) {
                sleep(1)   // let the video show the question
                button.tap()
                return dawaya.wait(for: .runningForeground, timeout: 15)
            }
            usleep(500_000)
        }
        return false
    }
}
