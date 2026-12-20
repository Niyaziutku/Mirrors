"""Local dialogue preprocessing and context-aware responses. No network services."""
import re

STRETCHED = {
    "yes": "yes", "yeah": "yeah", "yep": "yep", "no": "no", "nope": "nope",
    "please": "please", "okay": "okay", "ok": "ok", "wait": "wait", "stop": "stop",
    "help": "help", "hey": "hey", "hi": "hi", "hello": "hello", "wow": "wow",
    "yay": "yay", "why": "why", "what": "what", "sorry": "sorry", "thanks": "thanks",
    "really": "really", "cool": "cool", "god": "god", "nice": "nice", "oh": "oh",
    "go": "go", "run": "run", "fine": "fine", "finally": "finally", "great": "great",
    "evet": "evet", "hayır": "hayır", "tamam": "tamam", "да": "да", "нет": "нет",
}
REPLIES = {
    'yes': 'Evet', 'yeah': 'Evet', 'yep': 'Evet', 'no': 'Hayır', 'nope': 'Hayır',
    'sure': 'Tabii', 'of course': 'Elbette', 'okay': 'Tamam', 'ok': 'Tamam',
    'wait': 'Bekle', 'wait a minute': 'Bir dakika bekle', 'stop': 'Dur', 'help': 'İmdat',
    'hey': 'Hey', 'hi': 'Selam', 'hello': 'Merhaba', 'good morning': 'Günaydın',
    'good night': 'İyi geceler', 'see you': 'Görüşürüz', 'see you later': 'Sonra görüşürüz',
    'thank you': 'Teşekkür ederim', 'thanks': 'Teşekkürler', "you're welcome": 'Rica ederim',
    'what': 'Ne', 'why': 'Neden', 'please': 'Lütfen', 'really': 'Gerçekten mi',
    'i am cold': 'Üşüyorum', "i'm cold": 'Üşüyorum', "i'm fine": 'İyiyim',
    "i'm sorry": 'Özür dilerim', "i am sorry": 'Özür dilerim', 'got it': 'Anladım',
    'i see': 'Anlıyorum', 'i know': 'Biliyorum', 'never mind': 'Boş ver',
    "i don't know": 'Bilmiyorum', 'no way': 'Olamaz', 'come on': 'Hadi',
    "let's go": 'Hadi gidelim', 'i need a break': 'Biraz dinlenmem gerek',
    'can you give me a hand': 'Bana yardım eder misin', 'you got it': 'Tamamdır',
    'hold on': 'Bekle', 'take care': 'Kendine iyi bak', 'are you sure': 'Emin misin',
    'new game': 'Yeni oyun', 'load game': 'Oyunu yükle', 'save game': 'Oyunu kaydet',
    'continue': 'Devam et', 'settings': 'Ayarlar', 'main menu': 'Ana menü',
    'quit': 'Çık', 'cancel': 'İptal', 'retry': 'Tekrar dene', 'back': 'Geri',
    'are you okay': 'İyi misin', 'are you ok': 'İyi misin', 'are you alright': 'İyi misin',
    'are you coming': 'Geliyor musun', 'which way should i turn': 'Hangi yöne döneyim',
    'are you ready': 'Hazır mısın', 'are you there': 'Orada mısın', 'are you hurt': 'Yaralandın mı',
    'where are you': 'Neredesin', 'what happened': 'Ne oldu', 'what do you mean': 'Ne demek istiyorsun',
    'i know you': 'Seni tanıyorum', "i don't know you": 'Seni tanımıyorum',
    'do i know you': 'Seni tanıyor muyum', 'who are you': 'Sen kimsin',
    'can you hear me': 'Beni duyabiliyor musun', 'are you kidding me': 'Benimle dalga mı geçiyorsun',
    'i am ready': 'Hazırım', "i'm ready": 'Hazırım', "i'm tired": 'Yorgunum',
    'i am hungry': 'Acıktım', "i'm hungry": 'Acıktım', "don't worry": 'Merak etme',
    'hang on': 'Bir saniye', 'be careful': 'Dikkatli ol', 'follow me': 'Beni takip et',
    'get out': 'Çık dışarı', 'watch out': 'Dikkat et', 'hurry up': 'Acele et',
    'good luck': 'İyi şanslar', 'nice to meet you': 'Tanıştığıma memnun oldum',
    'you know what this means': 'Bunun ne anlama geldiğini biliyor musun',
    'press any key': 'Bir tuşa bas', 'game over': 'Oyun bitti', 'skip': 'Atla',
}
SIMPLE = {
    'ja': {'yes': 'はい', 'no': 'いいえ', 'yeah': 'うん', 'okay': 'わかった'},
    'ru': {'yes': 'Да', 'no': 'Нет', 'yeah': 'Ага', 'okay': 'Хорошо'},
}


def normalize(text):
    def word(m):
        raw = m[0]
        key = raw.lower()
        if key in STRETCHED or not re.search(r'(.)\1{2,}', key):
            return raw
        short = re.sub(r'(.)\1+', r'\1', key)
        for expected in STRETCHED:
            if len(key) > len(expected) and short == re.sub(r'(.)\1+', r'\1', expected):
                return expected.capitalize() if raw[0].isupper() else expected
        return raw
    return re.sub(r"\b[^\W\d_]*([^\W\d_])\1+[^\W\d_]*\b", word, text, flags=re.I)


def turkish(key, previous, scene):
    menu = bool(re.search(r'(?i)terms|button|menu|command|controls|ui[/_.]',scene))
    if key in ('right','left'):
        if menu or key=='left' or re.search(r'\b(which way|left|turn|direction|go where|where to|east|west)\b',previous):
            return 'Sağ' if key=='right' else 'Sol'
        return 'Doğru'
    if key == 'fine':
        return 'İyiyim' if re.search(r'\b(how are you|you (ok|okay|alright)|feeling|hurt)\b', previous) else 'Peki'
    if key in ('i am','i do','i did','i will','i can'):
        for pattern, answer in [
            (r'are you coming', 'Geliyorum'), (r'are you ready', 'Hazırım'),
            (r'are you (okay|ok|alright)', 'İyiyim'), (r'are you sure', 'Eminim'),
            (r'do you remember', 'Hatırlıyorum'), (r'do you know', 'Biliyorum'),
            (r'do you (love|like) me', 'Seni seviyorum'), (r'do you understand', 'Anlıyorum'),
            (r'did you see', 'Gördüm'), (r'can you hear', 'Duyabiliyorum'),
            (r'will you help', 'Yardım edeceğim')]:
            reply = {'are':'i am','do':'i do','did':'i did','can':'i can','will':'i will'}
            if reply[pattern.split()[0]] == key and re.search(pattern,previous):
                return answer
    if key in ("i'm sorry", "i am sorry", "sorry") and re.search(r'\b(passed away|died|dead|lost my)\b',previous):
        return 'Çok üzüldüm'
    if key=='save':
        return 'Kurtar' if not menu and re.search(r'\b(rescue|danger|drowning|save (her|him|me))\b', previous) else 'Kaydet'
    if key=='leave':
        return 'Çık' if menu else 'Ayrıl'
    if key=='help' and menu:
        return 'Yardım'
    if key=='charge':
        return 'Şarj et' if re.search(r'battery|phone|power', previous) else 'Hücum'
    return REPLIES.get(key)


def localize(source, pair, previous, scene, model, token):
    """Never normalize placeholders. Avoid modifying unknown names, codes and repeated letters."""
    parts = token.split(source)
    if pair.startswith(('en_', 'tr_', 'ru_')):
        parts[::2] = [normalize(s) for s in parts[::2]]
    clean = ''.join(parts)
    if not pair.startswith('en_'):
        return model(clean)
    def known(text):
        match = re.fullmatch(r'([\s"“‘…—-]*)([A-Za-z][A-Za-z ’\x27]*?)([\s.,!?…:;”"’~-]*)',text)
        if not match:
            return None
        before, body, after = match.groups()
        key = ' '.join(body.lower().replace('’',"'").split())
        target = pair.split('_')[1]
        answer = turkish(key, previous.lower(), scene) if target=='tr' else SIMPLE.get(target,{}).get(key)
        return before+answer+after if answer else None
    if len(parts)==1:
        return known(clean) or model(clean)
    if all(not any(c.isalpha() for c in s) or known(s) for s in parts[::2]):
        parts[::2]=[known(s) or s for s in parts[::2]]
        return ''.join(parts)
    return model(clean)
