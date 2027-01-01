class PlannedTemplate:
    # Planning needs only the file names a backend produces, so a planned template renders no text.
    def render(self, *arguments: object, **context: object) -> str:
        return ""
