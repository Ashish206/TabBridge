import Foundation
let args=CommandLine.arguments
func chunk(_ type:String,_ payload:Data)->Data {
    var result=Data(type.utf8)
    var size=UInt32(payload.count+8).bigEndian
    withUnsafeBytes(of:&size){result.append(contentsOf:$0)}
    result.append(payload)
    return result
}
var data=Data()
for (name,n,suffix) in [("icp4",16,""),("icp5",32,""),("icp6",32,"@2x"),("ic07",128,""),("ic08",256,""),("ic09",512,""),("ic10",512,"@2x"),("ic11",16,"@2x"),("ic12",32,"@2x"),("ic13",128,"@2x"),("ic14",256,"@2x")] {
    let path=URL(fileURLWithPath:args[1]).appendingPathComponent("icon_\(n)x\(n)\(suffix).png")
    data.append(chunk(name,try Data(contentsOf:path)))
}
try chunk("icns",data).write(to:URL(fileURLWithPath:args[2]))
