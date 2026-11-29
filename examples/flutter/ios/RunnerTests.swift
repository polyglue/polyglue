import integration_test
import XCTest

final class RunnerTests: XCTestCase {
    @MainActor
    func testFlutterIntegration() async throws {
        let plugin = IntegrationTestPlugin.instance()
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(90)

        while plugin.testResults == nil && clock.now < deadline {
            try await clock.sleep(for: .milliseconds(25))
        }

        let results = try XCTUnwrap(plugin.testResults, "Flutter did not report integration test results")
        XCTAssertFalse(results.isEmpty, "Flutter reported no integration tests")

        for (name, status) in results {
            XCTAssertEqual(status, "success", "Flutter integration test failed: \(name)")
        }
    }
}
