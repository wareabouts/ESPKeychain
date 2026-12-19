// macOS command line release tool. Uses only the system CryptoKit library.
// Run at the repository root. See docs/updates.md.
import Foundation
import CryptoKit

typealias Signing = P256.Signing
let files = FileManager.default
let root = URL(fileURLWithPath: files.currentDirectoryPath)
let secrets = files.homeDirectoryForCurrentUser.appendingPathComponent(".config/espkeychain")
let secret = secrets.appendingPathComponent("release.p256")
let header = root.appendingPathComponent("firmware/ESPKeychain/UpdateKey.h")
let output = root.appendingPathComponent("updates")
let profile = "switched"

func stop(_ reason: String) -> Never {
    FileHandle.standardError.write(Data(("Release stopped. " + reason + "\n").utf8))
    exit(1)
}
func hex(_ data: Data) -> String { data.map { String(format:"%02x",$0) }.joined() }

func publicHeader(_ key: Signing.PublicKey) -> Data {
    let bytes = Array(key.derRepresentation)
    var result = "#pragma once\n// Public release verification key. Private material stays on the signing Mac.\n"
    result += "static constexpr unsigned char releaseKey[]={\n"
    for offset in stride(from:0,to:bytes.count,by:12) {
        result += "  " + bytes[offset..<min(offset+12,bytes.count)].map { String(format:"0x%02x,",$0) }.joined() + "\n"
    }
    return Data((result+"};\n").utf8)
}

func initialize() throws {
    guard !files.fileExists(atPath: secret.path), !files.fileExists(atPath: header.path)
        else { stop("A signing key or public header exists. Restore the matching pair before signing.") }
    umask(0o077)
    try files.createDirectory(at:secrets,withIntermediateDirectories:true,attributes:[.posixPermissions:0o700])
    let key = Signing.PrivateKey()
    try key.rawRepresentation.write(to:secret,options:.withoutOverwriting)
    try publicHeader(key.publicKey).write(to:header,options:.withoutOverwriting)
    print("Created a private signing key outside the repository and the public UpdateKey.h.")
}

func releaseNotes() throws -> Data {
    let path = "design/release-notes.txt"
    var text = try String(contentsOf:root.appendingPathComponent(path),encoding:.utf8)
        .replacingOccurrences(of:"\r\n",with:"\n")
    if text.last=="\n" { text.removeLast() }
    let lines = text.components(separatedBy:"\n")
    guard (1...4).contains(lines.count) else { stop("Write 1–4 lines in \(path) for the OLED.") }
    let alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/-+!<>% ".utf8
    for (i,line) in lines.enumerated() {
        guard (1...19).contains(line.utf8.count), line.first != " ", line.last != " ",
              line.utf8.allSatisfy({ alphabet.contains($0) })
        else { stop("\(path) line \(i+1) needs 1–19 characters (A-Z, 0-9, .:/-+!<>% and internal spaces).") }
    }
    return Data((text+"\n").utf8)
}

func sign(_ key: Signing.PrivateKey, _ message: Data) throws -> Data {
    let signature = try key.signature(for:message)
    guard key.publicKey.isValidSignature(signature,for:message) else { stop("Signature check failed.") }
    return message + Data((hex(signature.derRepresentation)+"\n").utf8)
}

func readPublic() throws -> Signing.PublicKey {
    let lines = try String(contentsOf:header,encoding:.utf8)
    let bytes = lines.components(separatedBy:"0x").dropFirst().compactMap { UInt8($0.prefix(2),radix:16) }
    let key = try Signing.PublicKey(derRepresentation:Data(bytes))
    guard publicHeader(key)==Data(lines.utf8) else { stop("Restore the original public header.") }
    return key
}

func verify(_ publicKey: Signing.PublicKey, _ profile: String, _ version: Int, _ image: Data, _ message: Data, _ manifest: Data) throws {
    for path in ["/Users/", "/private/tmp/", "/home/"] {
        if image.range(of:Data(path.utf8)) != nil {
            stop("Found a local path in the build. Use the release compiler flags in docs/updates.md.")
        }
    }
    let tag = Data("ESPKeychain-C6-v1/\(profile)/\(version)\0".utf8)
    guard image.count>=1024, image.count<=0x1e0000, image[0]==0xe9,
          image[12]==13, image[13]==0, image.range(of:tag) != nil,
          image.range(of:publicKey.derRepresentation) != nil
    else { stop("Use the C6 application-only \(profile) image for build \(version) with this release key.") }
    guard manifest.starts(with:message), manifest.last==10, manifest.count<=352
    else { stop("Wrong \(profile) build, image or notes. Use the release commit and its design/release-notes.txt.") }
    let suffix = String(decoding:manifest.dropFirst(message.count).dropLast(),as:UTF8.self)
    let chars = Array(suffix)
    var bytes = Data()
    guard chars.count%2==0 else { stop("Invalid signature length.") }
    for i in stride(from:0,to:chars.count,by:2) {
        guard let byte = UInt8(String(chars[i...i+1]),radix:16) else { stop("Invalid signature.") }
        bytes.append(byte)
    }
    let signature = try Signing.ECDSASignature(derRepresentation:bytes)
    guard publicKey.isValidSignature(signature,for:message) else { stop("Untrusted \(profile) release.") }
}

func release(_ args: [String]) throws {
    guard let version = Int(args[2]), String(version)==args[2], (1...999999).contains(version)
        else { stop("Use a positive build number up to 999999.") }
    let notes = try releaseNotes()
    let publicKey = try readPublic()
    let publishing = args[1]=="prepare"
    let target = output.appendingPathComponent("\(profile)-\(version).bin")
    let manifestURL = output.appendingPathComponent("\(profile).txt")
    let image = try Data(contentsOf:publishing ? URL(fileURLWithPath:args[3]) : target)
    let message = Data("ESPKeychain-C6-v1|\(profile)|\(version)|\(image.count)|\(hex(Data(SHA256.hash(data:image))))\n".utf8) + notes
    let manifest: Data
    if publishing {
        guard !files.fileExists(atPath:target.path) else { stop("Build already exists. Increase KEYCHAIN_BUILD.") }
        if files.fileExists(atPath:manifestURL.path) {
            let fields = try String(contentsOf:manifestURL,encoding:.utf8).split(separator:"|")
            guard fields.count==5, let prior = Int(fields[2]), prior<version else { stop("Increase KEYCHAIN_BUILD.") }
        }
        let key = try Signing.PrivateKey(rawRepresentation:Data(contentsOf:secret))
        guard key.publicKey.derRepresentation==publicKey.derRepresentation else { stop("Restore the original signing key.") }
        manifest = try sign(key,message)
    } else { manifest = try Data(contentsOf:manifestURL) }
    try verify(publicKey,profile,version,image,message,manifest)
    print("\(profile) build \(version) verified, \(image.count) bytes")
    if publishing {
        try files.createDirectory(at:output,withIntermediateDirectories:true)
        try image.write(to:target,options:.withoutOverwriting)
        try manifest.write(to:manifestURL,options:.atomic)
        print("Prepared the square OLED release. Review updates/ before publishing.")
    }
}

let args = CommandLine.arguments
do {
    switch (args.count,args.dropFirst().first) {
    case (2,"init"): try initialize()
    case (4,"prepare"), (3,"verify"): try release(args)
    default: stop("Use init, prepare BUILD SWITCHED.bin, or verify BUILD.")
    }
} catch {
    stop("Check the input paths and key permissions. \(error.localizedDescription)")
}
