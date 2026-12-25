.pragma library

// Keep the settings default and one-off searches on the same provider codes.
var labels = {
    en: "English", hi: "Hindi", ar: "Arabic", bn: "Bengali", bg: "Bulgarian",
    ca: "Catalan", zh: "Chinese", hr: "Croatian", cs: "Czech", da: "Danish",
    nl: "Dutch", et: "Estonian", fi: "Finnish", fr: "French", de: "German",
    el: "Greek", gu: "Gujarati", he: "Hebrew", hu: "Hungarian", id: "Indonesian",
    it: "Italian", ja: "Japanese", kn: "Kannada", ko: "Korean", lv: "Latvian",
    lt: "Lithuanian", ms: "Malay", ml: "Malayalam", mr: "Marathi", ne: "Nepali",
    no: "Norwegian", fa: "Persian", pl: "Polish", pt: "Portuguese",
    pb: "Portuguese (Brazil)", pa: "Punjabi", ro: "Romanian", ru: "Russian",
    sr: "Serbian", si: "Sinhala", sk: "Slovak", sl: "Slovenian", es: "Spanish",
    sv: "Swedish", ta: "Tamil", te: "Telugu", th: "Thai", tr: "Turkish",
    uk: "Ukrainian", ur: "Urdu", vi: "Vietnamese"
}
var codes = Object.keys(labels)
var names = codes.map(code => labels[code])
