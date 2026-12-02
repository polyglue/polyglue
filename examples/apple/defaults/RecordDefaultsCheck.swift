import Defaults

@main
enum RecordDefaultsCheck {
    static func main() {
        let defaults = ProfileSettings(accountId: 7)
        let absent = ProfileSettings(biography: nil, accountId: 8)
        let empty = ProfileSettings(biography: "", accountId: 9)

        precondition(defaults.biography == "New user\0💡" && defaults.accountId == 7)
        precondition(defaults.retryCount == Int64.min && !defaults.disabled)
        precondition(defaults.scale.bitPattern == 0x80000000 && defaults.availability == .ready)
        precondition(defaults.attachment == nil && absent.biography == nil && empty.biography == "")
    }
}
