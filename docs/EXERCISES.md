# تمارين: اكسر الكود وبعدين صلّحه

الفكرة: كل تمرين بتعمل فيه **تعديل صغير** بيرجّع ثغرة حقيقية، وبعدين تكتشفها بنفسك بالأدوات، وتفهم ليه حصلت، وترجّعها صح.

## قبل ما تبدأ

```bash
git checkout -b exercises        # اشتغل في branch لوحده
make SAN=1 test attack           # لازم كله يكون PASS قبل ما تكسر أي حاجة
```

أدوات الاكتشاف اللي هتستخدمها:

| الأداة | بتلقط إيه |
|--------|-----------|
| `make SAN=1 test` | Buffer overflow / over-read / use-after-free / UB (ASan + UBSan) |
| `make attack` | ثغرات منطقية (traversal, smuggling, ...) بترجع status غلط أو تسرّب بيانات |
| `gdb ./build-san/test_utils` | تشوف الـ stack والميموري وقت الـ crash |
| `valgrind ./build/test_parser` | بديل لـ ASan (استخدم `make` العادي) |

**طريقة الشغل لكل تمرين:** (١) اقرا "التعديل" وطبقه، (٢) جاوب على سؤال "إيه اللي متوقع يحصل؟" قبل ما تشغل، (٣) شغّل وشوف الـ output، (٤) لاقي السطر المسبب في الـ stack trace، (٥) صلّح، (٦) ارجع للـ PASS.

---

## تمرين 1: Off-by-one في `safe_strncpy` (Stack Buffer Overflow)

**الملف:** `src/utils.c`

**التعديل:** غيّر شرط الـ loop من `i < max_size - 1` إلى `i < max_size`.

**اسأل نفسك:** لما `src` أطول من الـ buffer، الـ loop هيكتب لحد أنهي index؟ و `dst[i] = '\0'` بعده هتكتب فين؟

**شغّل:** `make SAN=1 test`

**المتوقع:** `AddressSanitizer: stack-buffer-overflow ... WRITE of size 1 ... in safe_strncpy src/utils.c:42`

**الدرس:** الـ off-by-one هو أشهر خطأ في C. بايت واحد بس يكتب فوق متغير تاني أو canary. لاحظ إن `make test` من غير `SAN=1` ممكن **يعدّي** لأن البايت الزيادة وقع على padding، والـ bug لسه موجود. ده ليه ASan مهم.

---

## تمرين 2: تصدّق الـ Content-Length (Heartbleed-style Over-read)

**الملف:** `src/parser.c` في `parse_request`

**التعديل:** بدل
```c
size_t n = avail < want ? avail : want;
```
اكتب `size_t n = want;`

**اسأل نفسك:** لو العميل بعت `Content-Length: 100` وبعت 3 bytes بس، `memcpy` هتنسخ 100 byte من فين؟

**شغّل:** `make SAN=1 test`  (وجرّب كمان `make SAN=1 attack`)

**المتوقع:** `AddressSanitizer: ... READ of size 100 ... in parse_request`

**الدرس:** ده نفس مبدأ Heartbleed: طول جاي من المهاجم بيتصدّق من غير ما يتقارن بالحجم الحقيقي. الـ over-read مش crash بس، ده **تسريب** لحاجات من الميموري (مفاتيح، requests ناس تانية).

**الإصلاح:** الطول المستخدم دايماً `min(المُدّعى, الموجود فعلاً)`.

---

## تمرين 3: ترتيب خاطئ: Validate قبل Decode (Path Traversal)

**الملف:** `src/parser.c` في آخر `parse_request_line`

**التعديل:** خلّي `sanitize_path` تشتغل على الـ `raw` **قبل** `url_decode` (بدل بعدها).

**اسأل نفسك:** `sanitize_path` بتدور على `..` حرفياً. لو الـ path جاي `/%2e%2e/etc/passwd` هتلاقي `..`؟ والـ decode اللي بعدها هيعمل إيه؟

**شغّل:** `make test attack`

**المتوقع:** اختبار `req encoded ..` يفشل، وفي `attack` هتلاقي traversal بيعدّي أو بيرجع status غلط.

**الدرس:** **Canonicalize ثم Validate**، مش العكس. أي تحويل (decode, normalize, lowercase) لازم يحصل قبل الفحص الأمني، وإلا المهاجم يخبّي الـ payload في الشكل المُرمَّز.

---

## تمرين 4: Double Decode

**الملف:** `src/parser.c`

**التعديل:** بعد `sanitize_path` الناجحة، نادي `url_decode` تاني على `req->path` (decode في مكان ثاني بالغلط، زي ما بيحصل لما طبقتين مختلفتين كل واحدة بتعمل decode).

**اسأل نفسك:** `/%252e%252e/` بعد decode أول بيبقى إيه؟ وبعد الثاني؟

**جرّب بإيدك:**
```bash
curl -si --path-as-is 'http://127.0.0.1:8080/%252e%252e/%252e%252e/etc/passwd'
```

**المتوقع:** هتلاقي السيرفر لسه بيرجع `403`، لأن طبقة `realpath` + `is_path_within_root` بتصد الـ path بعد ما بقى `../..`. شوف إنك لازم تكسر **الطبقتين** (اعمل تمرين 5 ب مع ده) عشان الثغرة تظهر فعلاً.

**الدرس:** الـ decode لازم يحصل **مرة واحدة بس** وفي مكان واحد. ده سبب ثغرات IIS/Tomcat القديمة المشهورة. والـ defense in depth هو اللي بيحميك لما طبقة واحدة تغلط.

---

## تمرين 5: Defense in Depth: شيل الطبقات واحدة واحدة

عندنا 3 طبقات ضد traversal: (أ) `sanitize_path`، (ب) `realpath` + `is_path_within_root`، (ج) `O_NOFOLLOW`.

**التعديل أ:** في `is_path_within_root` شيل `|| full_path[rlen] != '/'`.
شغّل `make attack`. هيفضل PASS لأن `sanitize_path` لسه بتصد. (ده درس: bug مستخبي ورا طبقة تانية.)

**التعديل ب:** اعمل `sanitize_path` ترجع `safe_strncpy(out, in, out_size)` بس (من غير أي فحص).
شغّل `make attack`.

**المتوقع:** `sibling-prefix dir  want=403 got=200  LEAK!`

الـ request `GET /../<root>-secret/s.txt` بيطلع بره الـ root لمجلد اسمه بيبدأ بنفس الـ prefix (`/tmp/x` و `/tmp/x-secret`)، والـ `strncmp` من غير فحص الـ `/` بيقول "جوّه الـ root".

**الدرس:** `strncmp(path, root, len)` لوحدها مش كفاية. لازم تتأكد إن الحرف اللي بعد الـ root هو `/`. وأي طبقة أمان بتعتمد على غيرها هي bug مستني.

---

## تمرين 6: `atoi` بدل `str_to_uint`

**الملف:** `src/parser.c` في `parse_headers`

**التعديل:** بدل `str_to_uint(h->value, &cl)` استخدم `req->content_length = atoi(h->value);` وشيل فحص `MAX_BODY_SIZE`.

**جرّب:**
```bash
printf 'POST / HTTP/1.1\r\nHost: x\r\nContent-Length: -1\r\n\r\n' | nc 127.0.0.1 8080
printf 'POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 99999999999\r\n\r\n' | nc 127.0.0.1 8080
```

**اسأل نفسك:** `-1` لما يتحول لـ `size_t` بيبقى كام؟ و `atoi` على رقم أكبر من `INT_MAX` بيرجع إيه؟ (undefined behavior.)

**الدرس:** Integer conversion هو أصل ثغرات كتير: signed/unsigned، truncation، wraparound.

---

## تمرين 7: ثغرة تكتشفها بـ GDB

شيل `-fstack-protector-strong` من الـ `Makefile` وغيّر `char buf[MAX_REQUEST_SIZE];` في `handle_client` لـ `char buf[256];`، وغيّر استدعاء `read_request` من `sizeof buf` لـ `MAX_REQUEST_SIZE` (يعني الـ size اللي بتبلّغه للدالة أكبر من الـ buffer الحقيقي).

ابعت request طويل، وشغّل السيرفر تحت gdb:
```bash
gdb -q ./build/tinyhttpd
(gdb) run 8080 www
# من terminal تاني:
python3 -c "print('A'*1000)" | nc 127.0.0.1 8080
(gdb) bt
(gdb) info registers rip
(gdb) x/20gx $rsp
```

**اسأل نفسك:** إيه اللي اتكتب فوق الـ return address؟ ليه PIE + canary + NX بتخلي الاستغلال أصعب بكتير؟ (ده بالظبط اللي بتتعلمه في pwn: تتخيل الـ stack layout وتعرف كل mitigation بتمنع إيه.)

---

## بعد التمارين

- ارجع للـ branch الأصلي: `git checkout main`
- جرّب تكتب fuzzer بسيط بـ Python يولّد requests عشوائية ويبعتها لـ `make SAN=1` build.
- زوّد feature (keep-alive أو threads) وشوف أنهي أمان اتكسر.
