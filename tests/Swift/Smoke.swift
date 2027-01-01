import Practice
import XCTest

final class Smoke: XCTestCase {
    func testQueryAndCommit() throws {
        let engine = try XCTUnwrap(gp_create(gp_version(), 9, Int32(GP_POSITIONAL_SUPERKO),
                                            Int32(GP_FORBID_SUICIDE)))
        defer { gp_destroy(engine) }
        var options = gp_options()
        var result = gp_result()
        var state = gp_state()
        XCTAssertTrue(gp_defaults(3, &options) == GP_OK)
        options.simulations = 40
        XCTAssertTrue(gp_search(engine, 1, &options, &result) == GP_OK)
        XCTAssertTrue(gp_get_state(engine, &state) == GP_OK && state.plies == 0)
        XCTAssertTrue(result.move >= 0 && gp_play(engine, state.turn, result.move) == GP_OK)
        XCTAssertTrue(gp_get_state(engine, &state) == GP_OK && state.plies == 1)
        XCTAssertEqual(gp_undo(engine), Int32(GP_OK))
        XCTAssertEqual(gp_get_state(engine, &state), Int32(GP_OK))
        XCTAssertEqual(state.plies, 0)
    }
}
