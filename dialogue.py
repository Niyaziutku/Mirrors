"""Local dialogue preprocessing and context-aware responses. No network services."""
import re

STRETCHED = {
    "fuck": "fuck", "shit": "shit", "damn": "damn", "hell": "hell",
    "yes": "yes", "yeah": "yeah", "yep": "yep", "no": "no", "nope": "nope",
    "please": "please", "okay": "okay", "ok": "ok", "wait": "wait", "stop": "stop",
    "help": "help", "hey": "hey", "hi": "hi", "hello": "hello", "wow": "wow",
    "yay": "yay", "why": "why", "what": "what", "sorry": "sorry", "thanks": "thanks",
    "really": "really", "cool": "cool", "god": "god", "nice": "nice", "oh": "oh",
    "good": "good", "so": "so", "too": "too", "look": "look", "free": "free", "well": "well",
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
    'fuck': 'Siktir', 'fuck you': 'Siktir git', 'fuck off': 'Siktir git',
    'fuck it': 'Sikerler', 'fuck this': 'Sikeyim böyle işi', 'oh fuck': 'Hassiktir',
    'shit': 'Bok', 'oh shit': 'Hassiktir', 'holy shit': 'Hassiktir',
    'bullshit': 'Hadi oradan', "don't give me that bullshit": 'Bana o saçmalıkları anlatma',
    'you bastard': 'Seni piç', 'asshole': 'Göt herif', 'son of a bitch': 'Orospu çocuğu',
    'you son of a bitch': 'Seni orospu çocuğu', 'damn it': 'Lanet olsun', 'dammit': 'Lanet olsun',
    'what the hell': 'Ne oluyor lan', 'what the fuck': 'Bu ne lan',
    'what the hell is going on': 'Ne oluyor lan burada', 'what the fuck is going on': 'Ne bok dönüyor burada',
    'get the hell out of here': 'Defol git buradan', 'get the fuck out of here': 'Siktir git buradan',
    'shut the fuck up': 'Kes lan sesini', 'shut up': 'Kes sesini', 'piss off': 'Defol',
    'give me a break': 'Hadi ama', "i'm on it": 'Hallediyorum', "i am on it": 'Hallediyorum',
    "i've got your back": 'Arkanı kollarım', 'i got your back': 'Arkanı kollarım',
    "i've got this": 'Ben hallederim', 'i got this': 'Ben hallederim',
    "it's up to you": 'Karar senin', "it is up to you": 'Karar senin',
    "we're running out of time": 'Zamanımız daralıyor', 'we are running out of time': 'Zamanımız daralıyor',
    "it's not your fault": 'Senin suçun değil', 'oh my god': 'Aman Tanrım',
    'hang in there': 'Biraz daha dayan', 'stay with me': 'Benimle kal', 'stay put': 'Kıpırdama',
    'stay out of this': 'Sen karışma', 'no worries': 'Sorun değil', 'you bet': 'Elbette',
    'are you serious': 'Ciddi misin', 'no kidding': 'Ciddi misin', 'i mean it': 'Ciddiyim',
    'cut it out': 'Kes şunu', "don't mention it": 'Lafı bile olmaz', 'forget it': 'Boş ver',
    "we've got to go": 'Gitmemiz gerek', "let's get out of here": 'Hadi buradan gidelim',
    'i owe you one': 'Sana bir borcum olsun', 'you owe me one': 'Bana bir borcun var',
    'what are you up to': 'Ne peşindesin', 'what gives': 'Ne oluyor',
    'resume': 'Devam et', 'load': 'Yükle', 'exit': 'Çıkış', 'inventory': 'Envanter',
    'apply': 'Uygula', 'apply changes': 'Değişiklikleri uygula', 'confirm': 'Onayla',
    'save and quit': 'Kaydet ve çık', 'quit game': 'Oyundan çık', 'return to title': 'Ana menüye dön',
    'quick save': 'Hızlı kaydet', 'quick load': 'Hızlı yükle', 'save slot': 'Kayıt yuvası',
    'are you sure you want to quit': 'Çıkmak istediğine emin misin',
    'are you sure you want to exit': 'Çıkmak istediğine emin misin',
    'are you sure you want to continue': 'Devam etmek istediğine emin misin',
    'controls': 'Kontroller', 'graphics': 'Grafik', 'audio': 'Ses', 'subtitles': 'Altyazılar',
    'equipment': 'Ekipman', 'quest log': 'Görev günlüğü', 'skills': 'Yetenekler',
    'new quest': 'Yeni görev', 'quest completed': 'Görev tamamlandı', 'objectives': 'Hedefler',
    'talk': 'Konuş', 'interact': 'Etkileşime geç', 'pick up': 'Al', 'equip': 'Kuşan',
    'unequip': 'Çıkar', 'discard': 'At', 'craft': 'Üret', 'use': 'Kullan',
    "that's none of your business": 'Bu seni ilgilendirmez', 'none of your business': 'Seni ilgilendirmez',
    'stay out of it': 'Sen karışma', 'what are you talking about': 'Neden bahsediyorsun',
    'not again': 'Yine mi', 'whatever': 'Neyse', 'well': 'Şey', 'ugh': 'Öf',
    "i didn't mean to hurt you": 'Seni incitmek istememiştim', "don't go": 'Gitme',
    'i love you': 'Seni seviyorum', 'i love you too': 'Ben de seni seviyorum',
    "it's all my fault": 'Her şey benim suçum', "i'm not sure": 'Emin değilim',
    'do you understand': 'Anlıyor musun', 'can you walk': 'Yürüyebiliyor musun',
    'do you trust me': 'Bana güveniyor musun', 'trust me': 'Bana güven',
    "i don't think so": 'Sanmıyorum', "you're right": 'Haklısın', "you're wrong": 'Yanılıyorsun',
    'are you kidding': 'Şaka mı yapıyorsun', "don't you dare": 'Sakın ha',
    'how come': 'Nasıl yani', "i'm coming": 'Geliyorum', 'wait for me': 'Beni bekle',
    "don't look back": 'Arkana bakma', 'stay away from me': 'Benden uzak dur',
    'we need to talk': 'Konuşmamız gerek', 'get down': 'Yere yat', 'look out': 'Dikkat et',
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
        squash = lambda s: re.sub(r'(.)\1+', r'\1', s)
        found = [w for w in STRETCHED if len(key) > len(w) and squash(key) == squash(w)]
        if not found:
            return raw
        # "goood" is good, "goddd" is god. Prefer the word whose doubled letters are present.
        doubled = lambda w: [m[0] for m in re.finditer(r'(.)\1', w)]
        expected = max(found, key=lambda w: sum(1 if d in key else -1 for d in doubled(w)))
        return expected.capitalize() if raw[0].isupper() else expected
    return re.sub(r"\b[^\W\d_]*([^\W\d_])\1+[^\W\d_]*\b", word, text, flags=re.I)


def turkish(key, previous, scene):
    menu = bool(re.search(r'(?i)terms|button|menu|command|controls|ui[/_.]',scene))
    # Resolve elliptical replies against the question, including polarity.
    for question, auxiliary, positive, negative in (
        ('do you trust me', 'do', 'Sana güveniyorum', 'Sana güvenmiyorum'),
        ('can you walk', 'can', 'Yürüyebiliyorum', 'Yürüyemiyorum'),
        ('can you move', 'can', 'Hareket edebiliyorum', 'Hareket edemiyorum'),
        ('can you swim', 'can', 'Yüzebiliyorum', 'Yüzemiyorum'),
        ('did you see', 'did', 'Gördüm', 'Görmedim'),
        ('did you hear', 'did', 'Duydum', 'Duymadım'),
        ('did you find', 'did', 'Buldum', 'Bulamadım'),
        ('do you remember', 'do', 'Hatırlıyorum', 'Hatırlamıyorum'),
        ('do you like', 'do', 'Hoşuma gidiyor', 'Hoşuma gitmiyor'),
        ('do you love', 'do', 'Seviyorum', 'Sevmiyorum'),
        ('do you know', 'do', 'Biliyorum', 'Bilmiyorum'),
        ('do you understand', 'do', 'Anlıyorum', 'Anlamıyorum'),
        ('are you hurt', 'am', 'Yaralandım', 'Yaralanmadım'),
        ('are you ready', 'am', 'Hazırım', 'Hazır değilim'),
        ('are you coming', 'am', 'Geliyorum', 'Gelmiyorum'),
        ('are you sure', 'am', 'Eminim', 'Emin değilim'),
        ('can you hear', 'can', 'Duyabiliyorum', 'Duyamıyorum'),
        ('can you see', 'can', 'Görebiliyorum', 'Göremiyorum'),
        ('will you help', 'will', 'Yardım edeceğim', 'Yardım etmeyeceğim'),
    ):
        if re.match(re.escape(question)+r"\b", previous.strip()):
            if key == 'i '+auxiliary:
                return positive
            neg = {'do':"don't",'did':"didn't",'am':"am not",'can':"can't",'will':"won't"}[auxiliary]
            if key in ('i '+neg, 'i '+auxiliary+' not') or (auxiliary=='am' and key=="i'm not"):
                return negative
    if key=='well' and (menu or re.search(r'\b(water|village|bucket)\b',previous)):
        return 'Kuyu'
    if key=='charge' and menu:
        return 'Şarj et' if 'battery' in previous else 'Hücum'
    if key in ('right','left'):
        if menu or key=='left' or re.search(r'\b(which way|left|turn|direction|go where|where to|east|west)\b',previous):
            return 'Sağ' if key=='right' else 'Sol'
        return 'Doğru'
    if key == 'fine':
        return 'İyiyim' if re.search(r'\b(how are you|you (ok|okay|alright)|feeling|hurt)\b', previous) else 'Peki'
    if key=='i am' and previous.strip().startswith(('are you okay','are you ok','are you alright')):
        return 'İyiyim'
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
    # Resolve complete replies inside a multi-sentence line without eating punctuation
    # around speaker tags. Keep unfamiliar sentences together for the neural model.
    def phrases(text):
        direct=known(text)
        if direct:
            return direct
        segments=re.split(r'(?<=[.!?…])(?=\s+[A-Za-z])',text)
        if len(segments)<2 or len(segments)>32:
            return None
        chunks=[known(part) if any(c.isalpha() for c in part) else part for part in segments]
        if all(chunks):
            return ''.join(chunks)
        # Don't split names or abbreviations after a single full stop.
        if any(chunks) and any(part.rstrip().endswith(('!', '?', '…', '...')) for part in segments[:-1]):
            return ''.join(chunk or model(part) for chunk,part in zip(chunks,segments))
        return None

    if pair=='en_tr' and len(parts)==3 and re.fullmatch(r'\[\w+\]|%s|\$\w+',parts[1]):
        action = re.fullmatch(r"(?i) to (interact|continue|open the door|jump|start|skip|talk|pick up|attack|run)([.!?]*)",parts[2])
        if parts[0].casefold()=='press ' and action:
            verb={'interact':'Etkileşime geçmek','continue':'Devam etmek','open the door':'Kapıyı açmak',
                  'jump':'Zıplamak','start':'Başlamak','skip':'Atlamak','talk':'Konuşmak',
                  'pick up':'Almak','attack':'Saldırmak','run':'Koşmak'}[action[1].lower()]
            return verb+' için '+parts[1]+' tuşuna bas'+action[2]
        messages=re.fullmatch(r'(?i) new messages?([.!?]*)',parts[2])
        if messages and parts[0].casefold()=='you have ':
            return parts[1]+' yeni mesajın var'+messages[1]
        # Keep a variable inside its sentence instead of translating two fragments.
        if re.fullmatch(r'(?i)we need ',parts[0]) and re.fullmatch(r'(?i) to help us[.!?]*',parts[2]):
            return 'Bize yardım etmesi için '+parts[1]+' gerekiyor'+parts[2][11:]
        if parts[0].strip() and parts[2].strip() and not known(parts[0]) and 'Alex' not in clean:
            with_name=model(parts[0]+'Alex'+parts[2])
            if with_name.count('Alex')==1 and with_name!=parts[0]+'Alex'+parts[2]:
                return with_name.replace('Alex',parts[1])
    if len(parts)==1:
        return phrases(clean) or model(clean)
    snippets = [phrases(s) if any(c.isalpha() for c in s) else s for s in parts[::2]]
    if None not in snippets:
        parts[::2]=snippets
        return ''.join(parts)
    # A repeated format marker must remain verbatim even with a long, multi-line message.
    if any(mark in ('\n',r'\n','\r\n') for mark in parts[1::2]):
        parts[::2]=[value if value is not None else model(s) for s,value in zip(parts[::2],snippets)]
        return ''.join(parts)
    return model(clean)
