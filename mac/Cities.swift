import Foundation

struct City:Identifiable {
    let name:String, province:String, slug:String, command:String
    var id:String {command}
    var label:String {
        let region=province=="直辖市" ? "China" : (province.applyingTransform(.toLatin,reverse:false) ?? province).folding(options:.diacriticInsensitive,locale:nil).replacingOccurrences(of:" ",with:"")
        return tr(slug+" · "+region,province+" · "+name)
    }
    static let catalog:[City] = [
        ("杭州","浙江","Hangzhou",3027,12016),("北京","直辖市","Beijing",3990,11641),
        ("苏州","江苏","Suzhou",3130,12059),("宿州","安徽","Suzhou-AH",3365,11698),
        ("上海","直辖市","Shanghai",3123,12147),("广州","广东","Guangzhou",2313,11326),
        ("深圳","广东","Shenzhen",2254,11406),("成都","四川","Chengdu",3066,10407),
        ("南京","江苏","Nanjing",3206,11880),("武汉","湖北","Wuhan",3059,11431),
        ("西安","陕西","Xian",3426,10894),("宁波","浙江","Ningbo",2987,12155),
        ("无锡","江苏","Wuxi",3157,12030),("重庆","直辖市","Chongqing",2956,10655),
        ("天津","直辖市","Tianjin",3912,11720),("青岛","山东","Qingdao",3607,12038),
        ("长沙","湖南","Changsha",2823,11294),("合肥","安徽","Hefei",3182,11723),
        ("厦门","福建","Xiamen",2448,11809),("福州","福建","Fuzhou",2608,11930),
        ("郑州","河南","Zhengzhou",3475,11363),("济南","山东","Jinan",3665,11712),
        ("大连","辽宁","Dalian",3891,12161),("沈阳","辽宁","Shenyang",4181,12343),
        ("哈尔滨","黑龙江","Harbin",4580,12653),("昆明","云南","Kunming",2504,10271),
        ("珠海","广东","Zhuhai",2227,11358),("东莞","广东","Dongguan",2302,11375),
        ("佛山","广东","Foshan",2302,11312),("温州","浙江","Wenzhou",2799,12070)
    ].map{ name,province,slug,x,y in
        let command=slug=="Hangzhou" ? "city=1":slug=="Beijing" ? "city=2":"place=\(slug),\(x),\(y)"
        return City(name:name,province:province,slug:slug,command:command)
    }
    static func normalize(_ text:String)->String {
        var s=text.lowercased().replacingOccurrences(of:" ",with:"").replacingOccurrences(of:"省",with:"")
        if s.hasSuffix("市"){s.removeLast()}
        return s
    }
    static func local(_ text:String)->[City]{
        let q=normalize(text)
        guard !q.isEmpty else{return []}
        return catalog.filter{$0.name==q || $0.province+$0.name==q || $0.slug.lowercased().hasPrefix(q)}
    }
    static func online(_ rows:[[String:Any]],query:String)->[City]{
        let codes=["PPLC","PPLA","PPLA2","PPLA3","PPLA4","PPL"]
        var seen=Set<String>()
        var ranked=[(Int,City)]()
        for row in rows {
            guard row["country_code"] as? String=="CN",let name=row["name"] as? String,
                let code=row["feature_code"] as? String,let rank=codes.firstIndex(of:code),
                let x=row["latitude"] as? Double,let y=row["longitude"] as? Double,
                (3...54).contains(x),(73...136).contains(y) else{continue}
            let latin=name.applyingTransform(.toLatin,reverse:false) ?? name
            let slug=String(latin.folding(options:.diacriticInsensitive,locale:nil).filter{$0.isASCII && ($0.isLetter || $0.isNumber)}.prefix(14))
            guard !slug.isEmpty else{continue}
            let a=Int((x*100).rounded()),b=Int((y*100).rounded())
            let province=row["admin1"] as? String ?? "CN"
            let command="place=\(slug),\(a),\(b)"
            guard seen.insert(command).inserted else{continue}
            let exact=normalize(name)==normalize(query) || normalize(slug)==normalize(query)
            ranked.append((rank+(exact ? 0:10),City(name:name,province:province,slug:slug,command:command)))
        }
        return ranked.sorted{$0.0<$1.0}.map{$0.1}
    }
}
