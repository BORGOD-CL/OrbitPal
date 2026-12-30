from draft_text import clean_draft

def test_terms():
    assert clean_draft('检查 github上的 codex项目 ，看看 coder destop ？')=='检查 GitHub上的 Codex项目，看看 Qoder Desktop？'
    assert clean_draft('orbit pal 与 esp32 s3、qoder desktop')=='OrbitPal 与 ESP32-S3、Qoder Desktop'
    assert clean_draft('3:00之前完成 。')=='3:00之前完成。'

def test_boundaries():
    for sample in ['coder','codex_test','github.com','https://github.com/codex','~/codex/db',
                   'github/issues','`github`','coder@example.com','a-b/codex','mycodex','3.14','']:
        assert clean_draft(sample)==sample
