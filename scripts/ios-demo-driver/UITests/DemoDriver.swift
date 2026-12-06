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
    func testOpenSharedLink() throws {
        let text = ProcessInfo.processInfo.environment["DEMO_LINK"] ?? ""
        let link = try XCTUnwrap(URL(string: text), "no DEMO_LINK")
        XCUIDevice.shared.system.open(link)
        XCTAssertTrue(safari.wait(for: .runningForeground, timeout: 30), "Safari didn't open")

        let add = safari.links["ضيفها في دوايا"]
        XCTAssertTrue(add.waitForExistence(timeout: 60), "the page didn't show the list")
        NSLog("dawaya: the link page shows the list")
        sleep(3)   // let the video show the page
        add.tap()

        // "Open in “دوايا”?" comes from Safari or from the system, depending on the iOS version.
        let open = [safari.alerts.buttons["Open"], springboard.alerts.buttons["Open"],
                    safari.buttons["Open"], springboard.buttons["Open"]]
        let deadline = Date().addingTimeInterval(20)
        var tapped = false
        while !tapped && Date() < deadline {
            if let button = open.first(where: { $0.exists }) {
                sleep(1)
                button.tap()
                tapped = true
            } else {
                usleep(300_000)
            }
        }
        XCTAssertTrue(tapped, "iPhone didn't ask to open دوايا")
        XCTAssertTrue(dawaya.wait(for: .runningForeground, timeout: 20), "دوايا didn't open")
        NSLog("dawaya: the link opened the app")

        let added = dawaya.descendants(matching: .any)
            .matching(NSPredicate(format: "label CONTAINS %@", "اتضاف")).firstMatch
        if added.waitForExistence(timeout: 15) {
            NSLog("dawaya: the app says the list was added")
        } else {
            NSLog("dawaya: could not read the app's screen")
        }
        sleep(4)
    }
}
